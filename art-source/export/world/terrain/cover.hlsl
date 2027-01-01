// Unreal Custom node. Linear RGB inputs: Soil (silt), Cover (UV0), Stone and Moss.
// Grain is noise at 340 cm, Blade at 39 cm, Bank the original bank mask.
// Return Float3 base color, additional scalar outputs Roughness, Specular and Coat.
float wet = saturate(Cover.r);
Roughness = lerp(.93, .54, wet);
Specular = lerp(.065, .33, wet);
Coat = .18 * Bank;
float3 turf = lerp(float3(.022,.035,.009),float3(.116,.139,.032),saturate((Blade-.32)/.39));
float3 base = lerp(Soil*float3(.64,.77,.41),turf,Cover.b);
float3 crag = Stone*lerp(float3(.27,.29,.26),float3(.74,.67,.54),saturate((Grain-.39)/.22));
crag = lerp(crag,Moss*float3(.57,.74,.19),.72*saturate((Blade-.46)/.28));
return lerp(base,crag,Cover.g);
