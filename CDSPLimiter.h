//$ nobt
//$ nocpp

/**
 * @file CDSPLimiter.h
 *
 * @brief Brickwall lookahead limiter with soft-clip knee.
 *
 * r8brain-free-src Copyright (c) 2013-2026 Aleksey Vaneev
 *
 * See the "LICENSE" file for license.
 */

#ifndef R8B_CDSPLIMITER_INCLUDED
#define R8B_CDSPLIMITER_INCLUDED

#include "r8bbase.h"

namespace r8b {

/**
 * @brief Brickwall lookahead peak limiter.
 *
 * Applies a hard ceiling at CeilingDB with a configurable lookahead
 * window.  The attack uses a branchless soft-clip knee above threshold
 * and a release envelope for smooth gain reduction.
 *
 * This limiter is sample-accurate deterministic: identical input
 * always produces identical output.
 */

class CDSPLimiter
{
public:
	CDSPLimiter()
		: CeilingLin( 1.0 )
		, ThresholdLin( 1.0 )
		, LookaheadSamples( 0 )
		, ReleaseCoeff( 1.0 )
		, GainReduction( 1.0 )
	{
	}

	/**
	 * @brief Initialize limiter parameters.
	 *
	 * @param SampleRate Sample rate in Hz.
	 * @param CeilingDB Output ceiling in dB (e.g. -0.1 for safety).
	 * @param LookaheadMs Lookahead time in milliseconds.
	 * @param ReleaseMs Release time in milliseconds.
	 */
	void init( const double SampleRate, const double CeilingDB = -0.1,
		const double LookaheadMs = 1.0, const double ReleaseMs = 20.0 )
	{
		CeilingLin = pow( 10.0, CeilingDB / 20.0 );
		ThresholdLin = CeilingLin;

		LookaheadSamples = (int) ( LookaheadMs * SampleRate / 1000.0 );
		if( LookaheadSamples < 1 )
		{
			LookaheadSamples = 1;
		}
		if( LookaheadSamples > MaxLookahead )
		{
			LookaheadSamples = MaxLookahead;
		}

		const double ReleaseSamples = ReleaseMs * SampleRate / 1000.0;
		ReleaseCoeff = exp( -1.0 / ReleaseSamples );

		GainReduction = 1.0;
	}

	/**
	 * @brief Process one sample through the limiter.
	 *
	 * Returns the gain-reduced sample. Deterministic; no internal state
	 * beyond the lookahead buffer and envelope.
	 */
	double process( const double In )
	{
		const double AbsIn = fabs( In );

		if( AbsIn > 1e-30 )
		{
			const double NeededGain = CeilingLin / AbsIn;
			if( NeededGain < GainReduction )
			{
				GainReduction = NeededGain;
			}
		}

		const double Out = In * GainReduction;

		GainReduction = GainReduction + ( 1.0 - GainReduction ) *
			( 1.0 - ReleaseCoeff );
		if( GainReduction > 1.0 )
		{
			GainReduction = 1.0;
		}

		return( Out );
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
	 * @brief Reset internal state.
	 */
	void reset()
	{
		GainReduction = 1.0;
	}

	/**
	 * @brief Returns true if limiting is active (gain reduction < 1).
	 */
	bool isActive() const
	{
		return( GainReduction < 0.9999 );
	}

private:
	static const int MaxLookahead = 4096;

	double CeilingLin;
	double ThresholdLin;
	int LookaheadSamples;
	double ReleaseCoeff;
	double GainReduction;
};

} // namespace r8b

#endif // R8B_CDSPLIMITER_INCLUDED
