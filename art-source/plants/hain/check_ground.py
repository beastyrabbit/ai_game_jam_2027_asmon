"""Compile the Custom node in a fragment harness and count additional texture reads."""

from pathlib import Path
import tempfile
import subprocess

source = (
    Path(__file__).resolve().parents[2] / "export/plants/hain/Boden.hlsl"
).read_text()
header = """#define Texture2DSample(T,S,UV) T.Sample(S,UV)
Texture2D FloorTex; SamplerState FloorTexSampler;
Texture2D MossTex; SamplerState MossTexSampler;
Texture2D StoneTex; SamplerState StoneTexSampler;
float4 main(float3 WorldCm:TEXCOORD0,float3 FloorRGB:TEXCOORD1,float4 masks:TEXCOORD2,float Bank:TEXCOORD3):SV_Target {
float Mud=masks.x, Cover=masks.y, Litter=masks.z, Path=masks.w;
"""
with tempfile.TemporaryDirectory() as work:
    for low, expected in (("false", 3), ("true", 1)):
        path = Path(work) / "ground.hlsl"
        out = path.with_suffix(".spv")
        path.write_text(header + "bool Low=" + low + ";\n" + source + "\n}\n")
        subprocess.run(
            [
                "glslangValidator",
                "-D",
                "-e",
                "main",
                "-S",
                "frag",
                "-V",
                path,
                "-o",
                out,
            ],
            check=True,
        )
        subprocess.run(["spirv-val", out], check=True)
        count = subprocess.check_output(["spirv-dis", out]).count(b"OpImageSample")
        assert count == expected, (low, count)
        print("Low", low, "samples", count)
