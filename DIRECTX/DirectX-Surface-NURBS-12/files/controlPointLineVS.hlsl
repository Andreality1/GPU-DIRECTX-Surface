cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_INPUT
{
    float3 pos : POSITION;
    uint instanceID : SV_InstanceID; // Combined across all 81 patches (0 to 1943)
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
};

float3 GetRationalControlPoint(uint localID, float3 gridOffset)
{
    uint xIndex = localID % 4;
    uint zIndex = localID / 4;
    
    float3 basePos = float3((float)xIndex * 1.5f - 2.25f, 0.0f, (float)zIndex * 1.5f - 2.25f);
    
    float weight = 1.0f;
    if ((xIndex > 0 && xIndex < 3) && (zIndex > 0 && zIndex < 3)) {
        weight = 2.0f;
    } else if ((xIndex == 0 || xIndex == 3) && (zIndex == 0 || zIndex == 3)) {
        weight = 0.7071f;
    }
    
    float4 projectiveCP = float4(basePos * weight, weight);
    
    float3 cartesian = projectiveCP.xyz / projectiveCP.w;
    float wavePhase = u_time * 3.0f + ((float)xIndex * 1.5f) + ((float)zIndex * 1.5f);
    cartesian.y += sin(wavePhase) * 1.3f;
    projectiveCP.xyz = cartesian * projectiveCP.w;
    
    float3 final3D = projectiveCP.xyz / projectiveCP.w;
    
    // REMOVED THE WRONG SHIFT: final3D.x += 4.0f;
    
    // Append grid layout translation before calculating pipeline transforms
    return final3D + gridOffset;
}

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    
    // Deconstruct global instance ID into patch index and local rail ID
    uint patchIndex = input.instanceID / 24;
    uint lineID = input.instanceID % 24;
    
    // Compute Grid Offset for this instance
    int gridX = (int)(patchIndex % 9) - 4;
    int gridZ = (int)(patchIndex / 9) - 4;
    float patchSpacing = 8.0f;
    float3 gridOffset = float3((float)gridX * patchSpacing, 0.0f, (float)gridZ * patchSpacing);
    
    uint startCP = 0;
    uint endCP   = 0;
    
    if (lineID < 12) 
    {
        uint row = lineID / 3;
        uint col = lineID % 3;
        startCP = row * 4 + col;
        endCP   = startCP + 1;
    }
    else 
    {
        uint col = (lineID - 12) / 3;
        uint row = (lineID - 12) % 3;
        startCP = row * 4 + col;
        endCP   = (row + 1) * 4 + col;
    }
    
    // Get points with the instanced grid translation built-in
    float3 pA = GetRationalControlPoint(startCP, gridOffset);
    float3 pB = GetRationalControlPoint(endCP, gridOffset);
    
    float3 dir = pB - pA;
    float dist = length(dir);
    float3 targetDir = (dist > 0.0001f) ? dir / dist : float3(0, 0, 1);
    
    float3 localZ = targetDir;
    float3 localX = normalize(cross(abs(localZ.y) < 0.99f ? float3(0, 1, 0) : float3(1, 0, 0), localZ));
    float3 localY = cross(localZ, localX);
    
    float3 objectSpacePos = input.pos;
    objectSpacePos.z *= dist;
    
    float3 finalWorldPos = pA + 
                           localX * objectSpacePos.x + 
                           localY * objectSpacePos.y + 
                           localZ * objectSpacePos.z;
                           
    output.pos = mul(float4(finalWorldPos, 1.0f), viewProj);
    return output;
}