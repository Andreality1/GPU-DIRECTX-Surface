cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_INPUT
{
    float3 instanceOffset : INSTANCE_OFFSET; // Fed from Slot 1 (Advances per instance)
    uint vertexID : SV_VertexID;             // Control point index (0 to 15)
};

struct VS_OUTPUT
{
    float3 instanceOffset : INSTANCE_OFFSET;
    uint vertexID : VERTEX_ID;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    output.instanceOffset = input.instanceOffset;
    output.vertexID = input.vertexID;
    return output;
}