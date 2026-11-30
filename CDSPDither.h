//$ nobt
//$ nocpp

/**
 * @file CDSPDither.h
 *
 * @brief Deterministic TPDF dither with splitmix64 PRNG and
 * per-channel seed isolation.
 *
 * r8brain-free-src Copyright (c) 2013-2026 Aleksey Vaneev
 *
 * See the "LICENSE" file for license.
 */

#ifndef R8B_CDSPDITHER_INCLUDED
#define R8B_CDSPDITHER_INCLUDED

#include "r8bbase.h"

namespace r8b {

/**
 * @brief 64-bit splitmix PRNG — fast, high-quality, deterministic.
 *
 * State is initialized from a user seed and optional channel index.
 * Two consecutive uniform [0,1) draws sum to a triangular (TPDF) dither
 * sample in [-1, 1).
 */

class CDSPDitherPRNG
{
public:
	CDSPDitherPRNG()
		: State( 0 )
	{
	}

	/**
	 * @brief Seed the generator.
	 *
	 * @param Seed 64-bit seed value.
	 * @param ChannelOffset Channel index offset; guarantees different
	 * streams for different channels derived from the same seed.
	 */
	void seed( const uint64_t Seed, const int ChannelOffset = 0 )
	{
		State = splitmix64( Seed ^ (uint64_t) ( ChannelOffset * 0x9E3779B97F4A7C15ull ));
	}

	/**
	 * @brief Return a uniform double in [0, 1).
	 */
	double urand()
	{
		State += 0x9E3779B97F4A7C15ull;
		uint64_t z = State;
		z = ( z ^ ( z >> 30 )) * 0xBF58476D1CE4E5B9ull;
		z = ( z ^ ( z >> 27 )) * 0x94D049BB133111EBull;
		z = z ^ ( z >> 31 );
		return( (double) ( z >> 11 ) * ( 1.0 / 9007199254740992.0 ));
	}

	/**
	 * @brief Return a TPDF dither sample in [-1, 1).
	 *
	 * The sum of two independent uniform variates produces a triangular
	 * distribution, which is the correct noise shaping for TPDF dither.
	 */
	double tpdf()
	{
		return( urand() + urand() - 1.0 );
	}

	/**
	 * @brief Return the current internal state (for hash/comparison).
	 */
	uint64_t getState() const
	{
		return( State );
	}

private:
	uint64_t State;

	static uint64_t splitmix64( uint64_t x )
	{
		x += 0x9E3779B97F4A7C15ull;
		x = ( x ^ ( x >> 30 )) * 0xBF58476D1CE4E5B9ull;
		x = ( x ^ ( x >> 27 )) * 0x94D049BB133111EBull;
		x = x ^ ( x >> 31 );
		return( x );
	}
};

/**
 * @brief TPDF dither + bit-depth quantizer.
 *
 * Applies triangular-probability dither and quantizes to a target bit
 * depth.  Uses an internal CDSPDitherPRNG seeded per-instance and
 * per-channel.
 *
 * Typical usage:
 *   CDSPDither d;
 *   d.setBitDepth( 16 );
 *   d.setSeed( 17, 0 ); // channel 0
 *   double v = d.process( sample );
 */

class CDSPDither
{
public:
	CDSPDither()
		: BitDepth( 16 )
		, Scale( 32768.0 )
		, InvScale( 1.0 / 32768.0 )
	{
	}

	/**
	 * @brief Set target bit depth (e.g. 16, 24).
	 */
	void setBitDepth( const int BitDepth )
	{
		this -> BitDepth = BitDepth;
		Scale = (double) ( 1LL << ( BitDepth - 1 ));
		InvScale = 1.0 / Scale;
	}

	/**
	 * @brief Seed the internal PRNG.
	 *
	 * @param Seed 64-bit seed.
	 * @param ChannelOffset Per-channel offset; same Seed + ChannelOffset
	 * always produces the same dither sequence.
	 */
	void setSeed( const uint64_t Seed, const int ChannelOffset = 0 )
	{
		RNG.seed( Seed, ChannelOffset );
	}

	/**
	 * @brief Process one sample: apply TPDF dither and quantize.
	 *
	 * Returns the dithered, quantized value (still in double, but
	 * constrained to the target bit-depth grid).
	 */
	double process( const double In )
	{
		const double Dithered = In + RNG.tpdf() * InvScale;
		const double Quantized = floor( Dithered * Scale + 0.5 ) * InvScale;
		return( Quantized );
	}

	/**
	 * @brief Process a buffer in-place.
	 */
	void processBlock( double* const p, const int Len )
	{
		int i;
		for( i = 0; i < Len; i++ )
		{
			p[ i ] = process( p[ i ]);
		}
	}

	/**
	 * @brief Return the current PRNG state (for hash verification).
	 */
	uint64_t getRngState() const
	{
		return( RNG.getState());
	}

	/**
	 * @brief Return the bit-depth scale factor.
	 */
	double getScale() const
	{
		return( Scale );
	}

private:
	CDSPDitherPRNG RNG;
	int BitDepth;
	double Scale;
	double InvScale;
};

} // namespace r8b

#endif // R8B_CDSPDITHER_INCLUDED
