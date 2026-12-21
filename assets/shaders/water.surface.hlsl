// Water: three sine ripples tilt the normal, and the color lightens toward grazing angles
#include "SurfaceLib.hlsli"

//@param color crestColor 0.55 0.75 0.8
//@param float speed 1 range(0, 4)

Surface surf(SurfaceInput input)
{
    Surface s = input.base;
    float2 p = input.worldPos.xz;
    float time = input.time * input.params.speed;
    p += 0.7 * sin(p.yx * 0.9 + time * 0.35) + 0.35 * sin(p.yx * 2.3 - time * 0.5); // bend the waves off their lattice
    float a = dot(p, float2(1.7, 0.9)) + time * 1.6;
    float b = dot(p, float2(-1.1, 2.3)) + time * 2.1;
    float2 slope = float2(1.7, 0.9) * cos(a) * 0.05 + float2(-1.1, 2.3) * cos(b) * 0.035;
    float c = dot(p, float2(3.1, -1.3)) + 2.0 * sin(a * 0.37) + time * 2.7; // bent, so the pattern doesn't repeat as a grid
    slope += float2(3.1, -1.3) * cos(c) * 0.018;
    s.normal = normalize(float3(-slope.x, 1.0, -slope.y));
    float grazing = mkFresnel(s.normal, input.viewDir, 3.0);
    // Crests where both ripples line up read as lighter water
    float crest = smoothstep(1.2, 2.6, sin(a) + sin(b) + sin(c));
    s.albedo = lerp(lerp(input.base.albedo, float3(0.25, 0.5, 0.6), grazing), input.params.crestColor, crest * 0.25);
    s.roughness = 0.12;
    return s;
}
