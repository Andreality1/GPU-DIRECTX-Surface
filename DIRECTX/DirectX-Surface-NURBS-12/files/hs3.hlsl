cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_OUTPUT
{
    float3 instanceOffset : INSTANCE_OFFSET;
    uint vertexID : VERTEX_ID;
};

struct HS_CONSTANT_OUTPUT
{
    float edges[4] : SV_TessFactor;
    float inside[2] : SV_InsideTessFactor;
};

struct HS_OUTPUT
{
    float3 instanceOffset : INSTANCE_OFFSET;
    uint vertexID : VERTEX_ID;
};

// Patch Constant Function
HS_CONSTANT_OUTPUT ConstantHS(InputPatch<VS_OUTPUT, 16> ip, uint patchID : SV_PrimitiveID)
{
    HS_CONSTANT_OUTPUT output;
    // Set tessellation density (adjust values higher or lower for patch detail)
    output.edges[0] = 16.0f;
    output.edges[1] = 16.0f;
    output.edges[2] = 16.0f;
    output.edges[3] = 16.0f;
    output.inside[0] = 16.0f;
    output.inside[1] = 16.0f;
    return output;
}

[domain("quad")]
[partitioning("integer")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(16)]
[patchconstantfunc("ConstantHS")]
HS_OUTPUT main(InputPatch<VS_OUTPUT, 16> ip, uint i : SV_OutputControlPointID, uint patchID : SV_PrimitiveID)
{
    HS_OUTPUT output;
    output.instanceOffset = ip[i].instanceOffset;
    output.vertexID = ip[i].vertexID;
    return output;
}