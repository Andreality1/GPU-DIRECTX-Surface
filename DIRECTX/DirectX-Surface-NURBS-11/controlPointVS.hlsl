cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_INPUT
{
    float3 pos : POSITION;
    uint instanceID : SV_InstanceID;
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    
    uint xIndex = input.instanceID % 4;
    uint zIndex = input.instanceID / 4;
    
    float3 basePos = float3((float)xIndex * 1.5f - 2.25f, 0.0f, (float)zIndex * 1.5f - 2.25f);
    
    float weight = 1.0f;
    if ((xIndex > 0 && xIndex < 3) && (zIndex > 0 && zIndex < 3)) {
        weight = 2.0f;
    } else if ((xIndex == 0 || xIndex == 3) && (zIndex == 0 || zIndex == 3)) {
        weight = 0.7071f;
    }
    
    // Matching the amplified rolling ripple logic precisely
    float wavePhase = u_time * 3.0f + ((float)xIndex * 1.5f) + ((float)zIndex * 1.5f);
    basePos.y += sin(wavePhase) * 1.3f;
    
    basePos.x += 4.0f;
    
    float3 finalWorldPos = input.pos + basePos;
    output.pos = mul(float4(finalWorldPos, 1.0f), viewProj);
    
    return output;
}