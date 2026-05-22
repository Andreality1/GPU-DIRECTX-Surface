cbuffer ShaderData : register(b0) {
    float4x4 viewProj;
    float u_time;
    float3 padding;
};

struct VS_OUT {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD;
};

struct HS_CONSTANT_OUT {
    float Edges[4]  : SV_TessFactor;
    float Inside[2] : SV_InsideTessFactor;
};

struct HS_OUT {
    float3 pos : BEZIER_POS;
};

HS_CONSTANT_OUT ColorPatchConstantFunction(InputPatch<VS_OUT, 16> inputPatch, uint patchID : SV_PrimitiveID) {
    HS_CONSTANT_OUT output;
    // Tessellation factor (how smooth the surface is)
    float factor = 16.0; 
    output.Edges[0] = output.Edges[1] = output.Edges[2] = output.Edges[3] = factor;
    output.Inside[0] = output.Inside[1] = factor;
    return output;
}

[domain("quad")]
[partitioning("integer")]
[outputtopology("triangle_ccw")] // This will make the top side visible
[outputcontrolpoints(16)]
[patchconstantfunc("ColorPatchConstantFunction")]
HS_OUT main(InputPatch<VS_OUT, 16> ip, uint i : SV_OutputControlPointID, uint PatchID : SV_PrimitiveID) {
    HS_OUT output;
    output.pos = ip[i].pos.xyz;
    return output;
}