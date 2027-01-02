// Unreal Custom node. WorldCm = absolute UE position (east, south, up).
// Textures FloorTex, MossTex, StoneTex use wrapping sRGB color samplers.
// Mud, Cover, Litter, Path, Bank are linear terrain masks. Low is a static 0 or 1.
// Supply the existing linear forest floor sample in FloorRGB (164 cm).
// Output linear diffuse RGB and roughness. No extra reads for terrain masks.
float2 p = float2(WorldCm.x,-WorldCm.y);
float scale[5]={840,172,143,22,435};
float n[5]={0.5,0.5,0.5,0.5,0.5};
[unroll] for(int j=0;j<5;++j)
{
    if (Low && j>=2) continue;
    float2 q=p/scale[j];
    float2 i=floor(q), f=frac(q);
    f=f*f*(3-2*f);
    float4 values;
    [unroll] for(int k=0;k<4;++k)
    {
        float2 corner=i+float2(k&1,k>>1);
        float3 v=frac(corner.xyx*float3(0.1031,0.1030,0.0973));
        v+=dot(v,v.yzx+33.33);
        values[k]=frac((v.x+v.y)*v.z);
    }
    n[j]=lerp(lerp(values.x,values.y,f.x),lerp(values.z,values.w,f.x),f.y);
}
float2 uv = WorldCm.xy;
float drift = 0.645 + 0.31*(n[0]-0.5) + 0.106*(n[1]-0.5);
float mottling = Low ? 0.725 : 0.725+0.36*(n[2]-0.5)+0.162*(n[3]-0.5);
float peat = saturate((Mud+Path+0.17*mottling-0.08)/(0.86+0.30*Litter));
float damp = saturate((Mud+Bank+0.51*Path-0.04)/0.94);
float3 earth = FloorRGB*lerp(float3(0.84,0.63,0.46),float3(0.42,0.32,0.28),peat);
float moss = max(Cover*lerp(1,0.62,saturate((mottling-0.35)/0.56)),
                 lerp(1,0.28,saturate((mottling-0.48)/0.48))*saturate((0.74-Path)/0.69));
moss *= lerp(0.09,1,saturate((drift+Cover*0.11-0.61)/0.18));
float2 warp = float2(drift-0.645, mottling-0.725)*36;
float3 green = Texture2DSample(MossTex,MossTexSampler,(uv+warp)/72).rgb * float3(0.6615,0.7722,0.1782);
float gravel = saturate((0.61-drift)/0.13)*saturate((0.8-Path)/0.74);
float3 leafColor=FloorRGB;
float3 rock=FloorRGB*1.25;
float leafNoise=drift-0.145;
if (!Low)
{
    leafNoise=0.5+0.36*(n[4]-0.5);
    leafColor=Texture2DSample(FloorTex,FloorTexSampler,(uv+warp.yx)/93).rgb;
    rock=Texture2DSample(StoneTex,StoneTexSampler,(uv-warp)/172).rgb;
}
earth=lerp(earth,leafColor*float3(0.99,0.77,0.47),saturate((Litter*0.31+leafNoise-0.48)/0.23));
earth=lerp(earth,rock*float3(0.46,0.41,0.35),gravel);
float3 rgb=lerp(earth,green,moss);
float shade=saturate((WorldCm.z-1600)/1000)*lerp(0.96,0.47,saturate((drift-0.49)/0.23));
rgb=lerp(rgb,rgb*float3(0.18,0.35,0.29),shade);
rgb*=lerp(float3(1,1,1),float3(0.48,0.55,0.57),damp);
// Fade towards the same soil as the road shoulder before the buried mesh rim.
rgb=lerp(rgb,FloorRGB*float3(0.54,0.35,0.20),0.66*smoothstep(0.42,0.96,Path));
return float4(rgb,lerp(0.87,0.54,damp));
