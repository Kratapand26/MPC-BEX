/*
 * (C) 2026 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "stdafx.h"
#include "DialogueEnhancer.h"
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

int GetChannelIndexForMask(DWORD dwChannelMask, DWORD dwSpeakerBit, unsigned nChannels)
{
	if (!(dwChannelMask & dwSpeakerBit)) {
		return -1;
	}

	int index = 0;
	for (DWORD bit = 1; bit < dwSpeakerBit; bit <<= 1) {
		if (dwChannelMask & bit) {
			index++;
		}
	}

	return (index >= 0 && (unsigned)index < nChannels) ? index : -1;
}

template <typename BiquadCoeffsT>
BiquadCoeffsT NormalizeBiquad(double b0, double b1, double b2, double a0, double a1, double a2)
{
	BiquadCoeffsT c;
	c.b0 = (float)(b0 / a0);
	c.b1 = (float)(b1 / a0);
	c.b2 = (float)(b2 / a0);
	c.a1 = (float)(a1 / a0);
	c.a2 = (float)(a2 / a0);
	return c;
}

template <typename BiquadCoeffsT>
BiquadCoeffsT CalcHighPass(double f0, double Q, double Fs)
{
	if (Fs <= 0.0 || f0 <= 0.0 || f0 >= Fs * 0.45) {
		return BiquadCoeffsT{};
	}

	const double w0 = 2.0 * M_PI * f0 / Fs;
	const double cosw0 = cos(w0);
	const double alpha = sin(w0) / (2.0 * Q);

	return NormalizeBiquad<BiquadCoeffsT>(
		(1.0 + cosw0) * 0.5,
		-(1.0 + cosw0),
		(1.0 + cosw0) * 0.5,
		1.0 + alpha,
		-2.0 * cosw0,
		1.0 - alpha
	);
}

template <typename BiquadCoeffsT>
BiquadCoeffsT CalcPeakingEQ(double f0, double Q, double gainDB, double Fs)
{
	if (Fs <= 0.0 || f0 <= 0.0 || f0 >= Fs * 0.45 || std::abs(gainDB) < 1e-4) {
		return BiquadCoeffsT{};
	}

	const double A = pow(10.0, gainDB / 40.0);
	const double w0 = 2.0 * M_PI * f0 / Fs;
	const double cosw0 = cos(w0);
	const double alpha = sin(w0) / (2.0 * Q);

	return NormalizeBiquad<BiquadCoeffsT>(
		1.0 + alpha * A,
		-2.0 * cosw0,
		1.0 - alpha * A,
		1.0 + alpha / A,
		-2.0 * cosw0,
		1.0 - alpha / A
	);
}

template <typename BiquadCoeffsT>
BiquadCoeffsT CalcShelf(double f0, double S, double gainDB, double Fs, bool bHighShelf)
{
	if (Fs <= 0.0 || f0 <= 0.0 || f0 >= Fs * 0.45 || std::abs(gainDB) < 1e-4) {
		return BiquadCoeffsT{};
	}

	const double A = pow(10.0, gainDB / 40.0);
	const double w0 = 2.0 * M_PI * f0 / Fs;
	const double cosw0 = cos(w0);
	const double sinw0 = sin(w0);
	const double alpha = (sinw0 * 0.5) * sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
	const double twoSqrtAAlpha = 2.0 * sqrt(A) * alpha;

	if (bHighShelf) {
		return NormalizeBiquad<BiquadCoeffsT>(
			A * ((A + 1.0) + (A - 1.0) * cosw0 + twoSqrtAAlpha),
			-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0),
			A * ((A + 1.0) + (A - 1.0) * cosw0 - twoSqrtAAlpha),
			(A + 1.0) - (A - 1.0) * cosw0 + twoSqrtAAlpha,
			2.0 * ((A - 1.0) - (A + 1.0) * cosw0),
			(A + 1.0) - (A - 1.0) * cosw0 - twoSqrtAAlpha
		);
	}

	return NormalizeBiquad<BiquadCoeffsT>(
		A * ((A + 1.0) - (A - 1.0) * cosw0 + twoSqrtAAlpha),
		2.0 * A * ((A - 1.0) - (A + 1.0) * cosw0),
		A * ((A + 1.0) - (A - 1.0) * cosw0 - twoSqrtAAlpha),
		(A + 1.0) + (A - 1.0) * cosw0 + twoSqrtAAlpha,
		-2.0 * ((A - 1.0) + (A + 1.0) * cosw0),
		(A + 1.0) + (A - 1.0) * cosw0 - twoSqrtAAlpha
	);
}

} // namespace

CDialogueEnhancer::CDialogueEnhancer()
{
	UpdateCoefficients();
}

CDialogueEnhancer::~CDialogueEnhancer() = default;

void CDialogueEnhancer::SetLevel(int nLevel)
{
	nLevel = std::clamp(nLevel, (int)DIALOGUE_ENHANCE_OFF, (int)DIALOGUE_ENHANCE_HIGH);
	if (m_nLevel != nLevel) {
		const bool bWasOff = (m_nLevel == DIALOGUE_ENHANCE_OFF);
		m_nLevel = nLevel;
		if (bWasOff && nLevel != DIALOGUE_ENHANCE_OFF) {
			Reset();
		}
		UpdateCoefficients();
	}
}

void CDialogueEnhancer::UpdateChannelMapping(unsigned nChannels)
{
	m_nChannels = nChannels;
	m_nCenterIndex = -1;
	m_nLeftIndex = 0;
	m_nRightIndex = (nChannels >= 2) ? 1 : -1;

	if (nChannels <= 2) {
		return;
	}

	if (m_dwChannelMask) {
		m_nCenterIndex = GetChannelIndexForMask(m_dwChannelMask, SPEAKER_FRONT_CENTER, nChannels);
		const int leftIdx = GetChannelIndexForMask(m_dwChannelMask, SPEAKER_FRONT_LEFT, nChannels);
		const int rightIdx = GetChannelIndexForMask(m_dwChannelMask, SPEAKER_FRONT_RIGHT, nChannels);
		if (leftIdx >= 0 && rightIdx >= 0) {
			m_nLeftIndex = leftIdx;
			m_nRightIndex = rightIdx;
		}
	} else if (nChannels >= 5) {
		// Unmasked standard 5.x/7.x layout puts Front Center at index 2.
		// Leave 3ch (e.g. 2.1) and 4ch (e.g. Quad) on Front L/R M/S fallback.
		m_nCenterIndex = 2;
	}
}

void CDialogueEnhancer::SetFormat(unsigned nSampleRate, DWORD dwChannelMask, unsigned nChannels)
{
	const unsigned safeSampleRate = (nSampleRate > 0) ? nSampleRate : 48000;
	const bool bChanged = (m_nSampleRate != safeSampleRate || m_dwChannelMask != dwChannelMask || m_nChannels != nChannels);

	m_nSampleRate = safeSampleRate;
	m_dwChannelMask = dwChannelMask;

	if (bChanged) {
		UpdateChannelMapping(nChannels);
		UpdateCoefficients();
		Reset();
	}
}

void CDialogueEnhancer::Reset()
{
	m_stateLow.Reset();
	m_statePresence.Reset();
	m_stateClarity.Reset();
}

void CDialogueEnhancer::UpdateCoefficients()
{
	if (m_nLevel == DIALOGUE_ENHANCE_OFF) {
		m_lowCoeffs = {};
		m_presenceCoeffs = {};
		m_clarityCoeffs = {};
		m_fVoiceGain = 1.0f;
		m_fSideGain = 1.0f;
		return;
	}

	const bool bDedicatedCenter = (m_nCenterIndex >= 0);

	// 2400 Hz vocal intelligibility core + 5000 Hz consonant clarity shelf.
	// Dedicated Center stems can take stronger boost and an 85 Hz HPF without thinning stereo music.
	// Stereo / Mono / non-center mixes use a gentle 120 Hz low-shelf trim + subtle Mid/Side emphasis.
	double lowTrimDB = 0.0;
	double presenceGainDB = 0.0;
	double clarityGainDB = 0.0;

	switch (m_nLevel) {
	case DIALOGUE_ENHANCE_LOW:
		if (bDedicatedCenter) {
			presenceGainDB = 3.0;
			clarityGainDB  = 1.5;
			m_fVoiceGain   = 1.3335f; // +2.5 dB
			m_fSideGain    = 1.0f;
		} else {
			lowTrimDB      = -1.5;
			presenceGainDB = 2.5;
			clarityGainDB  = 1.2;
			m_fVoiceGain   = 1.1220f; // +1.0 dB
			m_fSideGain    = 0.9441f; // -0.5 dB
		}
		break;
	case DIALOGUE_ENHANCE_MED:
		if (bDedicatedCenter) {
			presenceGainDB = 5.0;
			clarityGainDB  = 2.5;
			m_fVoiceGain   = 1.6788f; // +4.5 dB
			m_fSideGain    = 1.0f;
		} else {
			lowTrimDB      = -2.5;
			presenceGainDB = 4.2;
			clarityGainDB  = 2.2;
			m_fVoiceGain   = 1.2589f; // +2.0 dB
			m_fSideGain    = 0.8913f; // -1.0 dB
		}
		break;
	case DIALOGUE_ENHANCE_HIGH:
		if (bDedicatedCenter) {
			presenceGainDB = 7.0;
			clarityGainDB  = 3.5;
			m_fVoiceGain   = 2.1135f; // +6.5 dB
			m_fSideGain    = 1.0f;
		} else {
			lowTrimDB      = -3.5;
			presenceGainDB = 6.0;
			clarityGainDB  = 3.2;
			m_fVoiceGain   = 1.4125f; // +3.0 dB
			m_fSideGain    = 0.8414f; // -1.5 dB
		}
		break;
	default:
		m_fVoiceGain = 1.0f;
		m_fSideGain = 1.0f;
		return;
	}

	const double Fs = (double)m_nSampleRate;
	if (bDedicatedCenter) {
		m_lowCoeffs = CalcHighPass<BiquadCoeffs>(85.0, 0.7071, Fs);
	} else {
		m_lowCoeffs = CalcShelf<BiquadCoeffs>(120.0, 0.8, lowTrimDB, Fs, false);
	}
	m_presenceCoeffs = CalcPeakingEQ<BiquadCoeffs>(2400.0, 0.9, presenceGainDB, Fs);
	m_clarityCoeffs  = CalcShelf<BiquadCoeffs>(5000.0, 0.8, clarityGainDB, Fs, true);
}

void CDialogueEnhancer::Process(float* pSamples, unsigned numSamples, unsigned nChannels)
{
	if (m_nLevel == DIALOGUE_ENHANCE_OFF || !pSamples || numSamples == 0 || nChannels == 0) {
		return;
	}

	if (m_nChannels != nChannels) {
		const bool bWasCenter = (m_nCenterIndex >= 0);
		UpdateChannelMapping(nChannels);
		if (bWasCenter != (m_nCenterIndex >= 0)) {
			UpdateCoefficients();
		}
		Reset();
	}

	if (nChannels == 1) {
		for (unsigned i = 0; i < numSamples; i++) {
			pSamples[i] = SoftLimit(ProcessVoiceChain(pSamples[i]));
		}
		return;
	}

	if (m_nCenterIndex >= 0 && (unsigned)m_nCenterIndex < nChannels) {
		const unsigned idx = (unsigned)m_nCenterIndex;
		for (unsigned i = 0; i < numSamples; i++) {
			float* sample = &pSamples[i * nChannels + idx];
			*sample = SoftLimit(ProcessVoiceChain(*sample));
		}
		return;
	}

	if (m_nLeftIndex >= 0 && m_nRightIndex >= 0
			&& (unsigned)m_nLeftIndex < nChannels
			&& (unsigned)m_nRightIndex < nChannels) {
		const unsigned idxL = (unsigned)m_nLeftIndex;
		const unsigned idxR = (unsigned)m_nRightIndex;
		for (unsigned i = 0; i < numSamples; i++) {
			float* frame = &pSamples[i * nChannels];
			const float l = frame[idxL];
			const float r = frame[idxR];
			const float m = (l + r) * 0.5f;
			const float s = (l - r) * 0.5f * m_fSideGain;

			const float mProc = ProcessVoiceChain(m);

			frame[idxL] = SoftLimit(mProc + s);
			frame[idxR] = SoftLimit(mProc - s);
		}
	}
}
