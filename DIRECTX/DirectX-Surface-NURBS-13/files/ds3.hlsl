cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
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

struct DS_OUTPUT
{
    float4 position : SV_Position;
    float3 worldPos : POSITION;
    float2 uv : TEXCOORD0;
};

// Bernstein Polynomial helper function for Bezier math
float Bernstein(int i, float t)
{
    if (i == 0) return (1.0f - t) * (1.0f - t) * (1.0f - t);
    if (i == 1) return 3.0f * t * (1.0f - t) * (1.0f - t);
    if (i == 2) return 3.0f * t * t * (1.0f - t);
    if (i == 3) return t * t * t;
    return 0.0f;
}

[domain("quad")]
DS_OUTPUT main(HS_CONSTANT_OUTPUT input, float2 uv : SV_DomainLocation, const OutputPatch<HS_OUTPUT, 16> patch)
{
    DS_OUTPUT output;
    output.uv = uv;

    // 1. Generate local 4x4 grid control points dynamically based on vertexID
    float3 localControlPoints[16];
    for(int i = 0; i < 16; ++i)
    {
        float x = (float)(i % 4) - 1.5f;
        float z = (float)(i / 4) - 1.5f;
        
        // Add a gentle dynamic wave effect using u_time so you can see the surfaces moving
        float y = sin(u_time + (x * 2.0f) + (z * 2.0f)) * 0.5f; 
        
        localControlPoints[i] = float3(x, y, z);
    }

    // 2. Evaluate the 3D Bezier Surface position using Bernstein polynomials
    float3 localPos = float3(0.0f, 0.0f, 0.0f);
    for (int j = 0; j < 4; ++j)
    {
        float b_j = Bernstein(j, uv.y);
        for (int k = 0; k < 4; ++k)
        {
            float b_k = Bernstein(k, uv.x);
            localPos += b_k * b_j * localControlPoints[j * 4 + k];
        }
    }

    // 3. APPLY INSTANCING TRANSFORMATION
    // Read the shared instance offset forwarded from the patch data
    float3 worldPos = localPos + patch[0].instanceOffset;

    output.worldPos = worldPos;
    output.position = mul(float4(worldPos, 1.0f), viewProj);

    return output;
}