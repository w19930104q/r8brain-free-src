/**
 * @file ratioflowtest.cpp
 *
 * @brief Ratio-flow test: verifies that dynamic ratio changes in
 * CDSPFracInterpolator do not cause source-sample repeats and produce
 * deterministic output regardless of feed block size.
 *
 * Reproduction: ratio-flow=1.0;feed193;set2.0;feed64;set0.5;flush
 *
 * r8brain-free-src Copyright (c) 2013-2026 Aleksey Vaneev
 * See the "LICENSE" file for license.
 */

#include "../CDSPFracInterpolator.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <cstdarg>

using r8b :: CDSPFracInterpolator;

static int gChecks = 0;
static int gFails  = 0;

static void check( const bool cond, const char* const fmt, ... )
{
	gChecks++;
	if( !cond )
	{
		gFails++;
		va_list ap;
		va_start( ap, fmt );
		printf( "FAIL: " );
		vprintf( fmt, ap );
		printf( "\n" );
		va_end( ap );
	}
}

// Run the ratio-flow scenario with the given feed-block size.
static std :: vector< double > runRatioFlow(
	const double* input,
	int seg1Len, int seg2Len, int seg3Len,
	int feedSize, double reqAtten )
{
	std :: vector< double > out;
	const int maxBlock = seg1Len + seg2Len + seg3Len;

	CDSPFracInterpolator fi( 1.0, 1.0, reqAtten, false, 0.0 );

	// Allocate output buffer large enough for worst-case upsampling.
	const int outBufCap = fi.getMaxOutLen( maxBlock ) + 256;
	std :: vector< double > obuf( outBufCap );

	// Segment 1: ratio 1.0
	int pos = 0;
	while( pos < seg1Len )
	{
		const int blk = ( pos + feedSize <= seg1Len ) ?
			feedSize : seg1Len - pos;
		double* op = &obuf[ 0 ];
		const int l = fi.process(
			const_cast< double* >( &input[ pos ]), blk, op );
		if( l > 0 )
		{
			out.insert( out.end(), &obuf[ 0 ], &obuf[ 0 ] + l );
		}
		pos += blk;
	}

	// Change to ratio 2.0
	fi.setRatio( 1.0, 2.0 );

	// Segment 2: ratio 2.0
	pos = seg1Len;
	while( pos < seg1Len + seg2Len )
	{
		const int blk = ( pos + feedSize <= seg1Len + seg2Len ) ?
			feedSize : seg1Len + seg2Len - pos;
		double* op = &obuf[ 0 ];
		const int l = fi.process(
			const_cast< double* >( &input[ pos ]), blk, op );
		if( l > 0 )
		{
			out.insert( out.end(), &obuf[ 0 ], &obuf[ 0 ] + l );
		}
		pos += blk;
	}

	// Change to ratio 0.5
	fi.setRatio( 1.0, 0.5 );

	// Segment 3: ratio 0.5
	pos = seg1Len + seg2Len;
	while( pos < seg1Len + seg2Len + seg3Len )
	{
		const int blk = ( pos + feedSize <=
			seg1Len + seg2Len + seg3Len ) ?
			feedSize : seg1Len + seg2Len + seg3Len - pos;
		double* op = &obuf[ 0 ];
		const int l = fi.process(
			const_cast< double* >( &input[ pos ]), blk, op );
		if( l > 0 )
		{
			out.insert( out.end(), &obuf[ 0 ], &obuf[ 0 ] + l );
		}
		pos += blk;
	}

	// Flush: feed zeros until no more output.
	{
		double zero = 0.0;
		int guard = 0;
		while( guard < maxBlock * 4 )
		{
			double* op = &obuf[ 0 ];
			const int l = fi.process( &zero, 1, op );
			if( l > 0 )
			{
				out.insert( out.end(), &obuf[ 0 ], &obuf[ 0 ] + l );
			}
			else
			{
				break;
			}
			guard++;
		}
	}

	return( out );
}

int main()
{
	const double reqAtten = 100.0;
	const int seg1Len = 193;
	const int seg2Len = 64;
	const int seg3Len = 128;
	const int totalIn = seg1Len + seg2Len + seg3Len;

	// Generate a deterministic input ramp.
	std :: vector< double > input( totalIn );
	int i;
	for( i = 0; i < totalIn; i++ )
	{
		input[ i ] = (double) ( i + 1 ) * 0.01;
	}

	// Method A: feed entire segments at once.
	std :: vector< double > outA = runRatioFlow(
		&input[ 0 ], seg1Len, seg2Len, seg3Len,
		totalIn, reqAtten );

	// Method B: feed 1 sample at a time.
	std :: vector< double > outB = runRatioFlow(
		&input[ 0 ], seg1Len, seg2Len, seg3Len,
		1, reqAtten );

	printf( "Method A (large blocks): %u output samples\n",
		(unsigned) outA.size());
	printf( "Method B (sample-by-sample): %u output samples\n",
		(unsigned) outB.size());

	// Compare sample-by-sample.
	const size_t minLen = outA.size() < outB.size() ?
		outA.size() : outB.size();

	int firstDiff = -1;
	double maxDiff = 0.0;
	size_t j;
	for( j = 0; j < minLen; j++ )
	{
		const double d = fabs( outA[ j ] - outB[ j ]);
		if( d > maxDiff )
		{
			maxDiff = d;
		}
		if( d > 1e-12 && firstDiff < 0 )
		{
			firstDiff = (int) j;
		}
	}

	if( firstDiff >= 0 )
	{
		printf( "First non-zero difference at output sample %d\n",
			firstDiff );
		printf( "  outA[%d] = %.10f\n", firstDiff, outA[ firstDiff ]);
		printf( "  outB[%d] = %.10f\n", firstDiff, outB[ firstDiff ]);
	}
	else
	{
		printf( "Outputs identical (max diff = %.2e)\n", maxDiff );
	}

	check( outA.size() == outB.size(),
		"output sizes differ: %u vs %u",
		(unsigned) outA.size(), (unsigned) outB.size());

	check( firstDiff < 0,
		"outputs diverge at sample %d (max diff %.2e)",
		firstDiff, maxDiff );

	// Verify monotonicity for Method A.
	{
		bool monotonic = true;
		size_t k;
		for( k = 1; k < outA.size(); k++ )
		{
			if( outA[ k ] < outA[ k - 1 ] - 1e-12 )
			{
				printf( "Non-monotonic at A[%u]: %.10f -> %.10f\n",
					(unsigned) k, outA[ k - 1 ], outA[ k ]);
				monotonic = false;
				break;
			}
		}
		check( monotonic, "output not monotonic (possible repeat)" );
	}

	printf( "\nCHECKS: %d  FAILURES: %d\n", gChecks, gFails );
	return( gFails == 0 ? 0 : 1 );
}
