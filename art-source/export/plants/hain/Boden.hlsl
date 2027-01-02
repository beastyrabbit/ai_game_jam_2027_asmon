// Unreal Custom node. WorldCm = absolute UE position (east, south, up).
// Textures FloorTex, MossTex, StoneTex use wrapping sRGB color samplers.
// Mud, Cover, Litter, Path, Bank are linear terrain masks. Low is a static 0 or 1.
// Includes the base floor read. Remove the external FloorRGB sample.
// Output linear diffuse RGB and roughness. No extra reads for terrain masks.
float2 p = float2(WorldCm.x,-WorldCm.y);
// Rotate the lattice between octaves. Reuse middle bands for UV displacement.
float scale[7]={840,389,172,137,69,32,14};
float n[7];
[unroll] for(int j=0;j<7;++j)
{
    p=float2(0.8*p.x-0.6*p.y,0.6*p.x+0.8*p.y);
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
float drift = 0.645 + dot(float4(n[0],n[1],n[2],n[4])-0.5,float4(0.194,0.154,0.137,0.105)) + 0.075*(n[5]-0.5) + 0.046*(n[6]-0.5);
float mottling = 0.725 + dot(float4(n[3],n[4],n[5],n[6])-0.5,float4(0.29,0.19,0.15,0.135));
float2 warp = (float2(n[2],n[3])-0.5)*38 + (float2(n[4],n[5])-0.5)*5 + (float2(n[1],n[0])-0.5)*float2(94,130);
float2 a = uv + warp;
float2 b = uv - warp.yx;
float3 base = Texture2DSample(FloorTex,FloorTexSampler,a/164).rgb;
float2 rotated = float2(0.8*b.x-0.6*b.y,0.6*b.x+0.8*b.y);
float3 leaves = Texture2DSample(FloorTex,FloorTexSampler,rotated/107).rgb;
float3 FloorRGB = lerp(base,leaves,saturate(0.5+0.82*(n[4]-n[3])));
float peat = saturate((Mud+Path+0.17*mottling-0.08)/(0.86+0.30*Litter));
float damp = saturate((Mud+Bank+0.51*Path-0.04)/0.94);
float3 earth = FloorRGB*lerp(float3(0.84,0.63,0.46),float3(0.42,0.32,0.28),peat);
float moss = max(Cover*lerp(1,0.62,saturate((mottling-0.35)/0.56)),
                 lerp(1,0.28,saturate((mottling-0.48)/0.48))*saturate((0.74-Path)/0.69));
moss *= lerp(0.09,1,saturate((drift+Cover*0.11-0.61)/0.18));
float3 green = Texture2DSample(MossTex,MossTexSampler,(float2(0.6*uv.x+0.8*uv.y,0.6*uv.y-0.8*uv.x)+1.55*warp.yx)/72).rgb * float3(0.646,0.821,0.1782);
// Reduce the directional bands in distant moss while preserving close detail.
float footprint=max(length(ddx(uv)),length(ddy(uv)));
green=lerp(green,float3(0.214,0.251,0.020),0.8*saturate((footprint-0.8)/2.8));
float gravel = saturate((0.61-drift)/0.13)*saturate((0.8-Path)/0.74);
float3 rock=dot(FloorRGB,float3(1,1,1))*(1.12/3);
float leafNoise=0.5+0.29*(n[1]-0.5)+0.15*(n[3]-0.5)+0.09*(n[5]-0.5);
if (!Low)
{
    rock=Texture2DSample(StoneTex,StoneTexSampler,b/172).rgb;
}
earth=lerp(earth,FloorRGB*float3(0.99,0.77,0.47),saturate((Litter*0.31+leafNoise-0.48)/0.23));
earth=lerp(earth,rock*float3(0.46,0.41,0.35),gravel);
float3 rgb=lerp(earth,green,moss);
float shade=saturate((WorldCm.z-1600)/1000)*lerp(0.96,0.47,saturate((drift-0.49)/0.23));
rgb=lerp(rgb,rgb*float3(0.18,0.35,0.29),shade);
rgb*=lerp(float3(1,1,1),float3(0.48,0.55,0.57),damp);
// Fade towards the same soil as the road shoulder before the buried mesh rim.
rgb=lerp(rgb,FloorRGB*float3(0.54,0.35,0.20),0.37*smoothstep(0.42,0.96,Path));
return float4(rgb,lerp(0.87,0.54,damp));
