vec3 filterRgb(vec3 encodedRgb, uint colorFilterKind)
{
    // Slot bits 28..29: 0=none, 1=white, 2=washed out, 3=less washed out.
    if (colorFilterKind == 0u)
        return encodedRgb;
    if (colorFilterKind == 1u)
        return vec3(1.0);

    // Hue is unchanged. RGB deviations from old lightness scale by
    // saturation * min(newL, 1-newL) / min(oldL, 1-oldL).
    // Keep the signed terms for generated floating-point images above 1.
    // This avoids hue extraction, its divisions, and sextant reconstruction;
    // encoded-byte truncation below retains the existing filter contract.
    precise float hi = max(max(encodedRgb.r, encodedRgb.g), encodedRgb.b);
    precise float lo = min(min(encodedRgb.r, encodedRgb.g), encodedRgb.b);
    precise float oldL = (lo + hi) * 0.5;
    if (oldL <= 0.0) return vec3(0.0);
    precise float newL = oldL * (colorFilterKind == 2u ? 1.8 : 1.2);
    precise float saturation = colorFilterKind == 2u ? 0.2 : 0.3;
    precise float denominator = oldL <= 0.5 ? oldL : 1.0 - oldL;
    precise float numerator = newL <= 0.5 ? newL : 1.0 - newL;
    precise float ratio = denominator != 0.0 ? saturation * numerator / denominator : 0.0;
    // Retain the legacy black result when HDR inputs produce nonpositive HSL value.
    precise float value = newL + (hi - lo) * ratio * 0.5;
    if (value <= 0.0) return vec3(0.0);
    precise vec3 rgb = (encodedRgb - vec3(oldL)) * ratio + vec3(newL);
    precise vec3 byteRgb = clamp(rgb * 255.0, vec3(0.0), vec3(255.0));
    return vec3(ivec3(byteRgb)) / 255.0;
}
