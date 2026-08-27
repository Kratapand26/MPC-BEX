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

CDialogueEnhancer::CDialogueEnhancer()
{
	UpdateCoefficients();
}

CDialogueEnhancer::~CDialogueEnhancer()
{
}

void CDialogueEnhancer::SetLevel(int nLevel)
{
	if (m_nLevel != nLevel) {
		m_nLevel = nLevel;
		UpdateCoefficients();
	}
}

void CDialogueEnhancer::SetFormat(unsigned nSampleRate, DWORD dwChannelMask)
{
	bool bChanged = (m_nSampleRate != nSampleRate || m_dwChannelMask != dwChannelMask);
	m_nSampleRate = (nSampleRate > 0) ? nSampleRate : 48000;
	m_dwChannelMask = dwChannelMask;
	if (bChanged) {
		UpdateCoefficients();
		Reset();
	}
}

void CDialogueEnhancer::Reset()
{
	m_stateHPF.Reset();
	m_statePresence.Reset();
	m_stateClarity.Reset();
}

void CDialogueEnhancer::UpdateCoefficients()
{
	if (m_nLevel == DIALOGUE_ENHANCE_OFF) {
		m_fCenterGain = 1.0f;
		return;
	}

	float fPresenceGainDB = 0.0f;
	float fClarityGainDB = 0.0f;

	switch (m_nLevel) {
	case DIALOGUE_ENHANCE_LOW:
		fPresenceGainDB = 3.0f;
		fClarityGainDB = 1.5f;
		m_fCenterGain = 1.4125f; // +3 dB
		break;
	case DIALOGUE_ENHANCE_MED:
		fPresenceGainDB = 5.0f;
		fClarityGainDB = 2.5f;
		m_fCenterGain = 1.778f;  // +5 dB
		break;
	case DIALOGUE_ENHANCE_HIGH:
		fPresenceGainDB = 7.0f;
		fClarityGainDB = 3.5f;
		m_fCenterGain = 2.238f;  // +7 dB
		break;
	default:
		m_fCenterGain = 1.0f;
		return;
	}

	const double Fs = (double)m_nSampleRate;

	// 1. High-Pass Filter: 80 Hz, Q = 0.7071
	{
		const double f0 = 80.0;
		const double Q = 0.7071;
		const double w0 = 2.0 * M_PI * f0 / Fs;
		const double cosw0 = cos(w0);
		const double alpha = sin(w0) / (2.0 * Q);

		const double b0 = (1.0 + cosw0) / 2.0;
		const double b1 = -(1.0 + cosw0);
		const double b2 = (1.0 + cosw0) / 2.0;
		const double a0 = 1.0 + alpha;
		const double a1 = -2.0 * cosw0;
		const double a2 = 1.0 - alpha;

		m_hpfCoeffs.b0 = (float)(b0 / a0);
		m_hpfCoeffs.b1 = (float)(b1 / a0);
		m_hpfCoeffs.b2 = (float)(b2 / a0);
		m_hpfCoeffs.a1 = (float)(a1 / a0);
		m_hpfCoeffs.a2 = (float)(a2 / a0);
	}

	// 2. Peaking EQ for Vocal Presence: 2500 Hz, Q = 1.0
	{
		const double f0 = 2500.0;
		const double Q = 1.0;
		const double A = pow(10.0, (double)fPresenceGainDB / 40.0);
		const double w0 = 2.0 * M_PI * f0 / Fs;
		const double cosw0 = cos(w0);
		const double alpha = sin(w0) / (2.0 * Q);

		const double b0 = 1.0 + alpha * A;
		const double b1 = -2.0 * cosw0;
		const double b2 = 1.0 - alpha * A;
		const double a0 = 1.0 + alpha / A;
		const double a1 = -2.0 * cosw0;
		const double a2 = 1.0 - alpha / A;

		m_presenceCoeffs.b0 = (float)(b0 / a0);
		m_presenceCoeffs.b1 = (float)(b1 / a0);
		m_presenceCoeffs.b2 = (float)(b2 / a0);
		m_presenceCoeffs.a1 = (float)(a1 / a0);
		m_presenceCoeffs.a2 = (float)(a2 / a0);
	}

	// 3. High-Shelf EQ for Consonant Clarity: 5000 Hz, Q = 0.7071
	{
		const double f0 = 5000.0;
		const double A = pow(10.0, (double)fClarityGainDB / 40.0);
		const double w0 = 2.0 * M_PI * f0 / Fs;
		const double cosw0 = cos(w0);
		const double sinw0 = sin(w0);
		const double alpha = (sinw0 / 2.0) * sqrt(2.0); // S = 1.0

		const double b0 = A * ((A + 1.0) + (A - 1.0) * cosw0 + 2.0 * sqrt(A) * alpha);
		const double b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0);
		const double b2 = A * ((A + 1.0) + (A - 1.0) * cosw0 - 2.0 * sqrt(A) * alpha);
		const double a0 = (A + 1.0) - (A - 1.0) * cosw0 + 2.0 * sqrt(A) * alpha;
		const double a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw0);
		const double a2 = (A + 1.0) - (A - 1.0) * cosw0 - 2.0 * sqrt(A) * alpha;

		m_clarityCoeffs.b0 = (float)(b0 / a0);
		m_clarityCoeffs.b1 = (float)(b1 / a0);
		m_clarityCoeffs.b2 = (float)(b2 / a0);
		m_clarityCoeffs.a1 = (float)(a1 / a0);
		m_clarityCoeffs.a2 = (float)(a2 / a0);
	}
}

void CDialogueEnhancer::Process(float* pSamples, unsigned numSamples, unsigned nChannels)
{
	if (m_nLevel == DIALOGUE_ENHANCE_OFF || !pSamples || numSamples == 0 || nChannels == 0) {
		return;
	}

	if (nChannels == 2) {
		// Stereo M/S processing
		for (unsigned i = 0; i < numSamples; i++) {
			float l = pSamples[i * 2];
			float r = pSamples[i * 2 + 1];
			float m = (l + r) * 0.5f;
			float s = (l - r) * 0.5f;

			float m_proc = m_stateHPF.Process(m, m_hpfCoeffs);
			m_proc = m_statePresence.Process(m_proc, m_presenceCoeffs);
			m_proc = m_stateClarity.Process(m_proc, m_clarityCoeffs);

			float l_out = m_proc + s;
			float r_out = m_proc - s;

			pSamples[i * 2]     = SoftLimit(l_out);
			pSamples[i * 2 + 1] = SoftLimit(r_out);
		}
	}
	else if (nChannels > 2) {
		// Multichannel Center isolation
		int centerIndex = -1;
		if (m_dwChannelMask & SPEAKER_FRONT_CENTER) {
			centerIndex = 0;
			for (DWORD bit = 1; bit < SPEAKER_FRONT_CENTER; bit <<= 1) {
				if (m_dwChannelMask & bit) {
					centerIndex++;
				}
			}
		} else if (nChannels >= 3) {
			centerIndex = 2; // Default standard 5.1/7.1 center index
		}

		if (centerIndex >= 0 && (unsigned)centerIndex < nChannels) {
			for (unsigned i = 0; i < numSamples; i++) {
				float c = pSamples[i * nChannels + centerIndex];
				float c_proc = m_stateHPF.Process(c, m_hpfCoeffs);
				c_proc = m_statePresence.Process(c_proc, m_presenceCoeffs);
				c_proc = m_stateClarity.Process(c_proc, m_clarityCoeffs);
				c_proc *= m_fCenterGain;
				pSamples[i * nChannels + centerIndex] = SoftLimit(c_proc);
			}
		}
	}
}
