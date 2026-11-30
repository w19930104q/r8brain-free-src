/**
 * @file overlap_test.cpp
 *
 * @brief Overlap buffer snapshot test for CDSPResampler.
 *
 * Verifies that when the input buffer overlaps with the resampler's internal
 * temporary buffers (input = output + 64), the output is identical to the
 * independent-buffer case.
 *
 * r8brain-free-src Copyright (c) 2013-2026 Aleksey Vaneev
 * See the "LICENSE" file for license.
 */

#include "../CDSPResampler.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>

using namespace r8b;

static double genTone( const int i, const double Freq, const double SrcRate )
{
	return( sin( 2.0 * 3.14159265358979323846 * Freq * i / SrcRate ));
}

int main()
{
	// Use 2x upsampling: single-processor chain, output in TmpBufs[0].
	// On next call, input = prevOutput + 64 triggers overlap with TmpBufs[0].
	const double SrcRate = 44100.0;
	const double DstRate = 88200.0;
	const int ChunkSize = 512;
	const int OverlapOffs = 64;
	const int TotalChunks = 6;
	const int TotalIn = ChunkSize * TotalChunks;

	printf( "=== CDSPResampler Overlap Snapshot Test ===\n" );
	printf( "SrcRate=%.0f DstRate=%.0f ChunkSize=%d OverlapOffs=%d\n",
		SrcRate, DstRate, ChunkSize, OverlapOffs );

	CFixedBuffer< double > Signal( TotalIn );
	int i;
	for( i = 0; i < TotalIn; i++ )
	{
		Signal[ i ] = genTone( i, 1000.0, SrcRate ) +
			genTone( i, 5500.0, SrcRate ) * 0.5;
	}

	printf( "\n[1] Independent buffer path...\n" );

	CDSPResampler24 resampIndep( SrcRate, DstRate, ChunkSize );

	const int MaxOutPerChunk = resampIndep.getMaxOutLen( ChunkSize ) + 128;
	const int MaxTotalOut = MaxOutPerChunk * ( TotalChunks + 8 ) + 4096;
	CFixedBuffer< double > OutIndep( MaxTotalOut );
	int outIndepLen = 0;

	for( i = 0; i < TotalChunks; i++ )
	{
		double* op;
		const int wc = resampIndep.process(
			&Signal[ i * ChunkSize ], ChunkSize, op );

		if( wc > 0 )
		{
			memcpy( &OutIndep[ outIndepLen ], op,
				(size_t) wc * sizeof( op[ 0 ]));
			outIndepLen += wc;
		}
	}

	const int FlushChunks = 8;
	CFixedBuffer< double > ZeroBuf( ChunkSize + OverlapOffs );
	memset( &ZeroBuf[ 0 ], 0,
		(size_t) ( ChunkSize + OverlapOffs ) * sizeof( ZeroBuf[ 0 ]));

	for( i = 0; i < FlushChunks; i++ )
	{
		double* op;
		const int wc = resampIndep.process(
			&ZeroBuf[ 0 ], ChunkSize, op );

		if( wc > 0 )
		{
			memcpy( &OutIndep[ outIndepLen ], op,
				(size_t) wc * sizeof( op[ 0 ]));
			outIndepLen += wc;
		}
	}

	printf( "  Independent output: %d samples\n", outIndepLen );

	printf( "\n[2] Overlapping buffer path (input = output + %d)...\n",
		OverlapOffs );

	CDSPResampler24 resampOver( SrcRate, DstRate, ChunkSize );

	CFixedBuffer< double > OutOver( MaxTotalOut );
	int outOverLen = 0;

	double* prevOp = R8B_NULL;

	for( i = 0; i < TotalChunks; i++ )
	{
		double* op;

		if( i == 0 )
		{
			// First chunk: normal call, no overlap possible yet.
			const int wc = resampOver.process(
				&Signal[ i * ChunkSize ], ChunkSize, op );

			if( wc > 0 )
			{
				memcpy( &OutOver[ outOverLen ], op,
					(size_t) wc * sizeof( op[ 0 ]));
				outOverLen += wc;
			}

			prevOp = op;
		}
		else
		{
			// Copy next signal chunk into prevOp + OverlapOffs.
			// Then call process() with the overlapping pointer.
			// This makes ip0 point into TmpBufAll, triggering the
			// overlap snapshot in CDSPResampler::process().
			memcpy( prevOp + OverlapOffs,
				&Signal[ i * ChunkSize ],
				(size_t) ChunkSize * sizeof( double ));

			const int wc = resampOver.process(
				prevOp + OverlapOffs, ChunkSize, op );

			if( wc > 0 )
			{
				memcpy( &OutOver[ outOverLen ], op,
					(size_t) wc * sizeof( op[ 0 ]));
				outOverLen += wc;
			}

			prevOp = op;
		}
	}

	// Flush with zeros, overlapping.
	for( i = 0; i < FlushChunks; i++ )
	{
		double* op;

		if( prevOp != R8B_NULL )
		{
			memcpy( prevOp + OverlapOffs, &ZeroBuf[ 0 ],
				(size_t) ChunkSize * sizeof( double ));
		}

		const int wc = resampOver.process(
			prevOp != R8B_NULL ? prevOp + OverlapOffs : &ZeroBuf[ 0 ],
			ChunkSize, op );

		if( wc > 0 )
		{
			memcpy( &OutOver[ outOverLen ], op,
				(size_t) wc * sizeof( op[ 0 ]));
			outOverLen += wc;
		}

		prevOp = op;
	}

	printf( "  Overlapping output: %d samples\n", outOverLen );

	printf( "\n[3] Comparison...\n" );

	if( outIndepLen != outOverLen )
	{
		printf( "  FAIL: output lengths differ (%d vs %d)\n",
			outIndepLen, outOverLen );
		return( 1 );
	}

	int mismatchCount = 0;
	double maxDiff = 0.0;
	int firstMismatch = -1;
	const double EPS = 1e-12;

	for( i = 0; i < outIndepLen; i++ )
	{
		const double diff = fabs( OutIndep[ i ] - OutOver[ i ]);

		if( diff > maxDiff )
		{
			maxDiff = diff;
		}

		if( diff > EPS )
		{
			if( firstMismatch < 0 )
			{
				firstMismatch = i;
			}
			mismatchCount++;
		}
	}

	if( mismatchCount == 0 )
	{
		printf( "  PASS: All %d samples match (max diff = %g)\n",
			outIndepLen, maxDiff );
	}
	else
	{
		printf( "  FAIL: %d mismatches out of %d samples\n",
			mismatchCount, outIndepLen );
		printf( "  First mismatch at sample %d\n", firstMismatch );
		printf( "  Max absolute difference: %g\n", maxDiff );
	}

	printf( "\n[4] Saving outputs...\n" );

	FILE* f;

	f = fopen( "artifacts/overlap_test_indep.raw", "wb" );
	if( f != R8B_NULL )
	{
		fwrite( &OutIndep[ 0 ], sizeof( double ),
			(size_t) outIndepLen, f );
		fclose( f );
		printf( "  Saved: artifacts/overlap_test_indep.raw\n" );
	}

	f = fopen( "artifacts/overlap_test_overlap.raw", "wb" );
	if( f != R8B_NULL )
	{
		fwrite( &OutOver[ 0 ], sizeof( double ),
			(size_t) outOverLen, f );
		fclose( f );
		printf( "  Saved: artifacts/overlap_test_overlap.raw\n" );
	}

	if( mismatchCount == 0 )
	{
		printf( "\n*** TEST PASSED ***\n" );
		return( 0 );
	}

	printf( "\n*** TEST FAILED ***\n" );
	return( 1 );
}
