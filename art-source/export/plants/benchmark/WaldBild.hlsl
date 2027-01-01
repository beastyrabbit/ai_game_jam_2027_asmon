// Unreal Material Custom expression, float4. UV starts at the top left.
// EyeXY is the camera offset in the ORIGINAL tree's local Unreal frame.
// Supply Atlas as a TextureObject and Pair as 3 * root + crown.
float frame = frac(atan2(EyeXY.x, EyeXY.y) / 6.28318530718) * 16.0;
float lo = floor(frame);
float2 tiles = round(Pair) * 16.0 + float2(lo, fmod(lo + 1.0, 16.0));
float2 a = float2(fmod(tiles.x, 12.0), floor(tiles.x / 12.0));
float2 b = float2(fmod(tiles.y, 12.0), floor(tiles.y / 12.0));
float2 uv = clamp(UV, 0.025, 0.975);
float2 dx = ddx(UV) / 12.0;
float2 dy = ddy(UV) / 12.0;
float4 first = Texture2DSampleGrad(Atlas, AtlasSampler, (a + uv) / 12.0, dx, dy);
float4 second = Texture2DSampleGrad(Atlas, AtlasSampler, (b + uv) / 12.0, dx, dy);
// Select neighbouring frames with a screen-space threshold to retain coverage.
return frac(frame) > Threshold ? second : first;
