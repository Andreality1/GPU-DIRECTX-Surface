cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_INPUT
{
    float3 pos : POSITION;
    uint instanceID : SV_InstanceID; // Combined across all 81 patches (0 to 1295)
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    
    // Deconstruct global instance ID into patch index and local node ID
    uint patchIndex = input.instanceID / 16;
    uint localNodeID = input.instanceID % 16;
    
    // Compute local control point indexing (0 to 3) for the animation
    uint xIndex = localNodeID % 4;
    uint zIndex = localNodeID / 4;
    
    float3 basePos = float3((float)xIndex * 1.5f - 2.25f, 0.0f, (float)zIndex * 1.5f - 2.25f);
    
    // Animation evaluation matching ds3.hlsl perfectly
    float wavePhase = u_time * 3.0f + ((float)xIndex * 1.5f) + ((float)zIndex * 1.5f);
    basePos.y += sin(wavePhase) * 1.3f;
    
    // REMOVED THE WRONG SHIFT: basePos.x += 4.0f; 
    
    // --- GRID INSTANCING TRANSFORMATION ---
    // Decode patchIndex back into 9x9 grid layout indices (-4 to 4)
    int gridX = (int)(patchIndex % 9) - 4;
    int gridZ = (int)(patchIndex / 9) - 4;
    float patchSpacing = 8.0f; // Matches main.cpp setup perfectly
    
    float3 gridOffset = float3((float)gridX * patchSpacing, 0.0f, (float)gridZ * patchSpacing);
    
    float3 finalWorldPos = input.pos + basePos + gridOffset;
    output.pos = mul(float4(finalWorldPos, 1.0f), viewProj);
    return output;
}