#pragma once
#include <cstddef>
#include <sonus/processing/builtins.hpp>
#include <span>

#if !defined(SONUS_SCALAR_ONLY) && defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#elif !defined(SONUS_SCALAR_ONLY) && (defined(__SSE2__) || defined(_M_X64))
#include <emmintrin.h>
#endif

namespace sonus::dsp
{
// Both comparisons must be ordered. In particular, NaNs must fail in every lane.
inline bool valid_gains(std::span<const double> levels) noexcept
{
    std::size_t i = 0;
#if !defined(SONUS_SCALAR_ONLY) && defined(__aarch64__) && defined(__ARM_NEON)
    auto valid = vdupq_n_u64(~0ULL);
    for (; i + 2 <= levels.size(); i += 2)
    {
        const auto values = vld1q_f64(levels.data() + i);
        const auto mask = vandq_u64(vcgeq_f64(values, vdupq_n_f64(0)), vcleq_f64(values, vdupq_n_f64(max_linear_gain)));
        valid = vandq_u64(valid, mask);
    }
    if (!vminvq_u32(vreinterpretq_u32_u64(valid)))
        return false;
#elif !defined(SONUS_SCALAR_ONLY) && (defined(__SSE2__) || defined(_M_X64))
    auto valid = _mm_castsi128_pd(_mm_set1_epi32(-1));
    for (; i + 2 <= levels.size(); i += 2)
    {
        const auto values = _mm_loadu_pd(levels.data() + i);
        const auto mask =
            _mm_and_pd(_mm_cmpge_pd(values, _mm_setzero_pd()), _mm_cmple_pd(values, _mm_set1_pd(max_linear_gain)));
        valid = _mm_and_pd(valid, mask);
    }
    if (_mm_movemask_pd(valid) != 3)
        return false;
#endif
    for (; i < levels.size(); ++i)
        if (!(levels[i] >= 0 && levels[i] <= max_linear_gain))
            return false;
    return true;
}
} // namespace sonus::dsp
