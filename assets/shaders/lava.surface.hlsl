// Lava: drifting value noise splits a dark crust from glowing cracks
float lavaHash(float2 p)
{
    return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453);
}

float lavaNoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lavaHash(i), lavaHash(i + float2(1, 0)), f.x), lerp(lavaHash(i + float2(0, 1)), lavaHash(i + float2(1, 1)), f.x), f.y);
}

//@param color glowColor 1 0.26 0.016
//@param float glow 5 range(0, 20)
//@param float speed 1 range(0, 4)
//@param data crust textures/lava_crust.png

Surface surf(SurfaceInput input)
{
    Surface s = input.base;
    float2 p = input.worldPos.xz * 0.9;
    float time = input.time * input.params.speed;
    float n = lavaNoise(p + time * float2(0.12, 0.07)) * 0.65 + lavaNoise(p * 2.7 - time * 0.2) * 0.35;
    float crack = 1.0 - smoothstep(0.02, 0.16, abs(n - 0.5));
    float3 rock = input.base.albedo * (0.4 + 1.6 * sampleParam(input.params.crust, input.worldPos.xz * 0.25).r);
    s.albedo = lerp(rock, float3(0.6, 0.12, 0.01), crack);
    s.emissive = input.params.glowColor * input.params.glow * crack * (0.85 + 0.15 * sin(time * 2.0 + n * 12.0));
    s.roughness = lerp(0.9, 0.5, crack);
    return s;
}
