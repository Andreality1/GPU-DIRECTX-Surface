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
    
    // Split into Patch Index (0 or 1) and Local Point Grid Index (0 to 15)
    uint patchID = input.instanceID / 16;
    uint localID = input.instanceID % 16;
    
    uint xIndex = localID % 4;
    uint zIndex = localID / 4;
    
    float x = 0.0f;
    float z = float(zIndex) - 1.5f;
    float y = 0.0f;
    
    if (patchID == 0)
    {
        // Matches the dynamic formula from vs1.hlsl
        x = float(xIndex) - 1.5f;
        y = sin(u_time + x) * cos(u_time + z) * 0.5f;
        if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
            y += sin(u_time * 2.0f) * 0.8f;
        }
    }
    else
    {
        // Matches the continuous boundary formula from vs2.hlsl
        x = (float(xIndex) - 1.5f) + 3.0f;
        if (xIndex == 0) {
            y = sin(u_time + 1.5f) * cos(u_time + z) * 0.5f;
        } 
        else if (xIndex == 1) {
            float y_p1_2 = sin(u_time + 0.5f) * cos(u_time + z) * 0.5f;
            if (zIndex > 0 && zIndex < 3) { y_p1_2 += sin(u_time * 2.0f) * 0.8f; }
            float y_p1_3 = sin(u_time + 1.5f) * cos(u_time + z) * 0.5f;
            y = 2.0f * y_p1_3 - y_p1_2;
        }
        else {
            y = 0.0f;
        }
    }
    
    float3 finalWorldPos = input.pos + float3(x, y, z);
    output.pos = mul(float4(finalWorldPos, 1.0f), viewProj);
    
    return output;
}