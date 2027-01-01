// Unreal Custom node, output float4. Feed family parameters from Rinde.json.
// LocalCm, Albedo, Tint and Moss are float3. PlateCm is float2.
// Angle is in degrees. Grain and WetNoise are linear 0..1 texture samples.
// Use alpha as a height contribution before normal blending.
float c, s;
sincos(radians(Angle), s, c);
float3 q = float3(c*LocalCm.x+s*LocalCm.z, LocalCm.y, c*LocalCm.z-s*LocalCm.x);
float2 p = float2(dot(q.xy, float2(0.82,0.57)),q.z) / max(PlateCm, 0.1);
p += float2(0.31,0.16)*(Grain-0.5);
float2 id = floor(p);
float2 f = frac(p);
float2 nearest = 8.0;
[unroll] for (int j=-1; j<=1; ++j) {
    [unroll] for (int i=-1; i<=1; ++i) {
        float2 offset = float2(i,j);
        float2 cell = id + offset;
        float2 seed = frac(sin(float2(dot(cell,float2(123.4,71.2)),
                                      dot(cell,float2(47.6,251.3))))*43758.54);
        float2 delta = offset + 0.2 + 0.6*seed - f;
        float d = dot(delta,delta);
        nearest = float2(min(nearest.x,d), min(nearest.y,max(nearest.x,d)));
    }
}
float edge = sqrt(nearest.y)-sqrt(nearest.x);
float plate = smoothstep(0.012,0.168,edge);
float lip = plate*(1.0-smoothstep(0.106,0.31,edge));
float moss = 0.72*smoothstep(0.71-0.37*Cover,0.88-0.37*Cover,WetNoise);
float3 base = Albedo * Tint * lerp(1.0,6.0*Moss,moss);
float strength = lerp(0.19,0.83,saturate((Grain-0.28)/0.39));
float3 color = base * lerp(1.0,0.22+0.80*plate+0.28*lip,strength);
return float4(color,strength*(plate+0.45*lip));
