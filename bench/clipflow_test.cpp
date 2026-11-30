// clipflow_test.cpp — clip-flow determinism harness for r8brain-free-src.
// C++03 compatible.
// Flow: seed17; hot-sine; clip-on; resample; reset; resample-again.

#include "../CDSPResampler.h"
#include "../CDSPDither.h"
#include "../CDSPLimiter.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>

using r8b :: CDSPResampler;
using r8b :: CDSPDither;
using r8b :: CDSPLimiter;

// Simple FNV-1a 64-bit hash for byte sequences.
static uint64_t fnv1a64( const void* const data, const size_t len )
{
	const uint8_t* p = (const uint8_t*) data;
	uint64_t h = 14695981039346656037ull;
	size_t i;
	for( i = 0; i < len; i++ )
	{
		h ^= (uint64_t) p[ i ];
		h *= 1099511628211ull;
	}
	return( h );
}

// Hash 64-bit values into a single 64-bit hash.
static uint64_t hashU64Array( const uint64_t* const vals, const int n )
{
	return( fnv1a64( vals, n * sizeof( uint64_t )));
}

int main()
{
	int failures = 0;

	printf( "=== clipflow_test: seed17; hot-sine; clip-on; resample; "
		"reset; resample-again ===\n\n" );

	const double SampleRate = 48000.0;
	const int BlockSize = 512;
	const int TotalBlocks = 40; // ~0.43 sec of audio
	const uint64_t DitherSeed = 17;
	const int BitDepth = 16;

	// --- Build hot sine: amplitude 2.0 (over 0 dBFS) ---
	const double SineAmp = 2.0;
	const double SineFreq = 1000.0;
	const int HotLen = BlockSize * TotalBlocks;

	std :: vector< double > hotL( HotLen );
	std :: vector< double > hotR( HotLen );

	int i;
	for( i = 0; i < HotLen; i++ )
	{
		const double t = (double) i / SampleRate;
		const double val = SineAmp * sin( 2.0 * 3.14159265358979324 *
			SineFreq * t );
		hotL[ i ] = val;
		hotR[ i ] = val * 0.9; // slightly different L/R
	}

	printf( "Generated hot sine: %d samples, amp=%.1f, freq=%.0f Hz\n",
		HotLen, SineAmp, SineFreq );
	printf( "  L peak = %.4f  R peak = %.4f\n",
		SineAmp, SineAmp * 0.9 );

	// --- Apply limiter (clip-on) ---
	CDSPLimiter limL, limR;
	limL.init( SampleRate, -0.1, 1.0, 20.0 );
	limR.init( SampleRate, -0.1, 1.0, 20.0 );

	limL.processBlock( &hotL[ 0 ], HotLen );
	limR.processBlock( &hotR[ 0 ], HotLen );

	// Verify limiting worked
	double peakL = 0.0, peakR = 0.0;
	for( i = 0; i < HotLen; i++ )
	{
		if( fabs( hotL[ i ] ) > peakL ) peakL = fabs( hotL[ i ] );
		if( fabs( hotR[ i ] ) > peakR ) peakR = fabs( hotR[ i ] );
	}
	const double ceiling = pow( 10.0, -0.1 / 20.0 );
	printf( "After limiter: L peak = %.6f  R peak = %.6f  (ceiling=%.6f)\n",
		peakL, peakR, ceiling );
	if( peakL > ceiling * 1.001 || peakR > ceiling * 1.001 )
	{
		printf( "FAIL: limiter did not contain peaks\n" );
		failures++;
	}

	// --- PASS 1: Resample ---
	std :: vector< double > outL1, outR1;
	{
		CDSPResampler rsL( SampleRate, SampleRate, BlockSize, 2.0, 140.0 );
		CDSPResampler rsR( SampleRate, SampleRate, BlockSize, 2.0, 140.0 );

		int pos = 0;
		while( pos < HotLen )
		{
			int bl = BlockSize;
			if( pos + bl > HotLen ) bl = HotLen - pos;

			double* opL = NULL;
			double* opR = NULL;
			const int lL = rsL.process( &hotL[ pos ], bl, opL );
			const int lR = rsR.process( &hotR[ pos ], bl, opR );

			if( lL > 0 ) outL1.insert( outL1.end(), opL, opL + lL );
			if( lR > 0 ) outR1.insert( outR1.end(), opR, opR + lR );

			pos += bl;
		}
	}

	printf( "Pass 1 resampled: L=%zu samples, R=%zu samples\n",
		outL1.size(), outR1.size());

	// --- RESET ---
	// Limiter and resampler state are reset by reconstructing.

	// --- PASS 2: Resample again (fresh resamplers = reset) ---
	std :: vector< double > outL2, outR2;
	{
		CDSPResampler rsL( SampleRate, SampleRate, BlockSize, 2.0, 140.0 );
		CDSPResampler rsR( SampleRate, SampleRate, BlockSize, 2.0, 140.0 );

		int pos = 0;
		while( pos < HotLen )
		{
			int bl = BlockSize;
			if( pos + bl > HotLen ) bl = HotLen - pos;

			double* opL = NULL;
			double* opR = NULL;
			const int lL = rsL.process( &hotL[ pos ], bl, opL );
			const int lR = rsR.process( &hotR[ pos ], bl, opR );

			if( lL > 0 ) outL2.insert( outL2.end(), opL, opL + lL );
			if( lR > 0 ) outR2.insert( outR2.end(), opR, opR + lR );

			pos += bl;
		}
	}

	printf( "Pass 2 resampled: L=%zu samples, R=%zu samples\n",
		outL2.size(), outR2.size());

	// Verify pass 1 == pass 2 (determinism of resampler without dither)
	if( outL1.size() == outL2.size() )
	{
		bool match = true;
		for( size_t j = 0; j < outL1.size(); j++ )
		{
			if( outL1[ j ] != outL2[ j ] ) { match = false; break; }
		}
		printf( "Resampler determinism (L): %s\n",
			match ? "PASS (bit-identical)" : "FAIL (diverged)" );
		if( !match ) failures++;
	}
	else
	{
		printf( "FAIL: pass 1/2 output sizes differ\n" );
		failures++;
	}

	// --- Apply dither + quantization to both passes ---
	CDSPDither ditherL1, ditherR1;
	CDSPDither ditherL2, ditherR2;

	ditherL1.setBitDepth( BitDepth );
	ditherL1.setSeed( DitherSeed, 0 );
	ditherR1.setSeed( DitherSeed, 1 );

	ditherL2.setBitDepth( BitDepth );
	ditherL2.setSeed( DitherSeed, 0 );
	ditherR2.setSeed( DitherSeed, 1 );

	// Record RNG states BEFORE processing (seed starting points)
	const uint64_t seedStartL1 = ditherL1.getRngState();
	const uint64_t seedStartR1 = ditherR1.getRngState();
	const uint64_t seedStartL2 = ditherL2.getRngState();
	const uint64_t seedStartR2 = ditherR2.getRngState();

	printf( "\n--- Seed starting points ---\n" );
	printf( "Pass1 L ch0 seed_start = 0x%016llX\n",
		(unsigned long long) seedStartL1 );
	printf( "Pass1 R ch1 seed_start = 0x%016llX\n",
		(unsigned long long) seedStartR1 );
	printf( "Pass2 L ch0 seed_start = 0x%016llX\n",
		(unsigned long long) seedStartL2 );
	printf( "Pass2 R ch1 seed_start = 0x%016llX\n",
		(unsigned long long) seedStartR2 );

	// Verify pass1 == pass2 seed start points
	{
		bool sm = ( seedStartL1 == seedStartL2 &&
			seedStartR1 == seedStartR2 );
		printf( "Seed start match P1/P2: %s\n",
			sm ? "PASS" : "FAIL" );
		if( !sm ) failures++;
	}

	// Verify L != R seed start (channel isolation)
	{
		bool ci = ( seedStartL1 != seedStartR1 );
		printf( "Channel seed isolation L!=R: %s\n",
			ci ? "PASS" : "FAIL (collision)" );
		if( !ci ) failures++;
	}

	// Hash seed starting points
	uint64_t seedStarts[ 4 ] = {
		seedStartL1, seedStartR1, seedStartL2, seedStartR2 };
	const uint64_t seedHash = hashU64Array( seedStarts, 4 );
	printf( "Seed-start hash: 0x%016llX\n",
		(unsigned long long) seedHash );

	// Apply dither
	ditherL1.processBlock( &outL1[ 0 ], (int) outL1.size());
	ditherR1.processBlock( &outR1[ 0 ], (int) outR1.size());
	ditherL2.processBlock( &outL2[ 0 ], (int) outL2.size());
	ditherR2.processBlock( &outR2[ 0 ], (int) outR2.size());

	// Convert to 16-bit integer samples for hashing
	std :: vector< int16_t > pcm1, pcm2;
	const double scale = ditherL1.getScale();

	for( size_t j = 0; j < outL1.size(); j++ )
	{
		double v = outL1[ j ] * scale;
		if( v > 32767.0 ) v = 32767.0;
		if( v < -32768.0 ) v = -32768.0;
		pcm1.push_back( (int16_t) floor( v + 0.5 ));
	}
	for( size_t j = 0; j < outR1.size(); j++ )
	{
		double v = outR1[ j ] * scale;
		if( v > 32767.0 ) v = 32767.0;
		if( v < -32768.0 ) v = -32768.0;
		pcm1.push_back( (int16_t) floor( v + 0.5 ));
	}

	for( size_t j = 0; j < outL2.size(); j++ )
	{
		double v = outL2[ j ] * scale;
		if( v > 32767.0 ) v = 32767.0;
		if( v < -32768.0 ) v = -32768.0;
		pcm2.push_back( (int16_t) floor( v + 0.5 ));
	}
	for( size_t j = 0; j < outR2.size(); j++ )
	{
		double v = outR2[ j ] * scale;
		if( v > 32767.0 ) v = 32767.0;
		if( v < -32768.0 ) v = -32768.0;
		pcm2.push_back( (int16_t) floor( v + 0.5 ));
	}

	// Hash the 16-bit PCM sequences
	const uint64_t pcmHash1 = fnv1a64( &pcm1[ 0 ],
		pcm1.size() * sizeof( int16_t ));
	const uint64_t pcmHash2 = fnv1a64( &pcm2[ 0 ],
		pcm2.size() * sizeof( int16_t ));

	printf( "\n--- Low-bit (16-bit) sequence hashes ---\n" );
	printf( "Pass 1 PCM hash: 0x%016llX  (%zu samples)\n",
		(unsigned long long) pcmHash1, pcm1.size());
	printf( "Pass 2 PCM hash: 0x%016llX  (%zu samples)\n",
		(unsigned long long) pcmHash2, pcm2.size());

	// The critical check: same seed must produce identical dithered output
	const bool ditherMatch = ( pcmHash1 == pcmHash2 );
	printf( "Dither determinism (P1==P2): %s\n",
		ditherMatch ? "PASS (same hash)" : "FAIL (different hash)" );
	if( !ditherMatch ) failures++;

	// Also verify passes produce non-trivial content (not all zeros)
	{
		bool allZero1 = true, allZero2 = true;
		for( size_t j = 0; j < pcm1.size() && allZero1; j++ )
			if( pcm1[ j ] != 0 ) allZero1 = false;
		for( size_t j = 0; j < pcm2.size() && allZero2; j++ )
			if( pcm2[ j ] != 0 ) allZero2 = false;
		if( allZero1 || allZero2 )
		{
			printf( "FAIL: dithered output is all zeros\n" );
			failures++;
		}
	}

	// --- Final RNG state hashes ---
	const uint64_t endStateL1 = ditherL1.getRngState();
	const uint64_t endStateR1 = ditherR1.getRngState();
	const uint64_t endStateL2 = ditherL2.getRngState();
	const uint64_t endStateR2 = ditherR2.getRngState();

	printf( "\n--- Final RNG states ---\n" );
	printf( "Pass1 L end_state = 0x%016llX\n",
		(unsigned long long) endStateL1 );
	printf( "Pass1 R end_state = 0x%016llX\n",
		(unsigned long long) endStateR1 );
	printf( "Pass2 L end_state = 0x%016llX\n",
		(unsigned long long) endStateL2 );
	printf( "Pass2 R end_state = 0x%016llX\n",
		(unsigned long long) endStateR2 );
	printf( "End-state P1==P2 (L): %s\n",
		endStateL1 == endStateL2 ? "PASS" : "FAIL" );
	printf( "End-state P1==P2 (R): %s\n",
		endStateR1 == endStateR2 ? "PASS" : "FAIL" );
	if( endStateL1 != endStateL2 || endStateR1 != endStateR2 ) failures++;

	printf( "\n=== RESULTS: %d failures ===\n", failures );
	return( failures == 0 ? 0 : 1 );
}
