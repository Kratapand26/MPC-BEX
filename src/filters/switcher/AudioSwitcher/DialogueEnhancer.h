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

#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>

enum DialogueEnhanceLevel {
	DIALOGUE_ENHANCE_OFF = 0,
	DIALOGUE_ENHANCE_LOW = 1,
	DIALOGUE_ENHANCE_MED = 2,
	DIALOGUE_ENHANCE_HIGH = 3,
};

class CDialogueEnhancer
{
private:
	struct BiquadCoeffs {
		float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
		float a1 = 0.0f, a2 = 0.0f;
	};

	struct BiquadState {
		float z1 = 0.0f;
		float z2 = 0.0f;

		inline void Reset() {
			z1 = 0.0f;
			z2 = 0.0f;
		}

		inline float Process(float in, const BiquadCoeffs& c) {
			const float out = in * c.b0 + z1;
			z1 = in * c.b1 - out * c.a1 + z2;
			z2 = in * c.b2 - out * c.a2;
			return out;
		}
	};

	int m_nLevel = DIALOGUE_ENHANCE_OFF;
	unsigned m_nSampleRate = 48000;
	DWORD m_dwChannelMask = 0;
	unsigned m_nChannels = 0;

	int m_nCenterIndex = -1;
	int m_nLeftIndex = 0;
	int m_nRightIndex = 1;

	BiquadCoeffs m_lowCoeffs;
	BiquadCoeffs m_presenceCoeffs;
	BiquadCoeffs m_clarityCoeffs;

	BiquadState m_stateLow;
	BiquadState m_statePresence;
	BiquadState m_stateClarity;

	float m_fVoiceGain = 1.0f;
	float m_fSideGain = 1.0f;

	inline float ProcessVoiceChain(float x) {
		x = m_stateLow.Process(x, m_lowCoeffs);
		x = m_statePresence.Process(x, m_presenceCoeffs);
		x = m_stateClarity.Process(x, m_clarityCoeffs);
		return x * m_fVoiceGain;
	}

	void UpdateChannelMapping(unsigned nChannels);
	void UpdateCoefficients();

public:
	CDialogueEnhancer();
	~CDialogueEnhancer();

	void SetLevel(int nLevel);
	int GetLevel() const { return m_nLevel; }

	void SetFormat(unsigned nSampleRate, DWORD dwChannelMask, unsigned nChannels = 0);
	void Reset();

	void Process(float* pSamples, unsigned numSamples, unsigned nChannels);

	static inline float SoftLimit(float x) {
		if (!std::isfinite(x)) {
			return 0.0f;
		}
		constexpr float kThreshold = 0.85f;
		constexpr float kHeadroom = 0.15f;
		if (x > kThreshold) {
			return kThreshold + kHeadroom * std::tanh((x - kThreshold) / kHeadroom);
		} else if (x < -kThreshold) {
			return -(kThreshold + kHeadroom * std::tanh((-x - kThreshold) / kHeadroom));
		}
		return x;
	}
};
