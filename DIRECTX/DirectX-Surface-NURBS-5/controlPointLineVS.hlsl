cbuffer ShaderData : register(b0)
{
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct VS_INPUT
{
    float3 pos : POSITION;
    uint instanceID : SV_InstanceID; // 0 to 47 (24 lines per patch * 2 patches)
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
};

// Helper function to evaluate the exact dynamic world space position of any control point
float3 GetControlPoint(uint patchID, uint localID)
{
    uint xIndex = localID % 4;
    uint zIndex = localID / 4;
    
    float x = 0.0f;
    float z = float(zIndex) - 1.5f;
    float y = 0.0f;
    
    if (patchID == 0)
    {
        // Mirrored exactly from vs1.hlsl dynamic equations
        x = float(xIndex) - 1.5f;
        y = sin(u_time + x) * cos(u_time + z) * 0.5f;
        if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
            y += sin(u_time * 2.0f) * 0.8f;
        }
    }
    else
    {
        // Mirrored exactly from vs2.hlsl boundary logic equations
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
    }
    return float3(x, y, z);
}

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    
    // Map instance IDs to a safe structural array layout
    uint patchID = input.instanceID / 24;
    uint lineID  = input.instanceID % 24;
    
    uint startCP = 0;
    uint endCP   = 0;
    
    if (lineID < 12) // Horizontal Row Rails
    {
        uint row = lineID / 3;
        uint col = lineID % 3;
        startCP = row * 4 + col;
        endCP   = startCP + 1;
    }
    else // Vertical Column Rails
    {
        uint col = (lineID - 12) / 3;
        uint row = (lineID - 12) % 3;
        startCP = row * 4 + col;
        endCP   = (row + 1) * 4 + col;
    }
    
    // Calculate vector directions between targets
    float3 pA = GetControlPoint(patchID, startCP);
    float3 pB = GetControlPoint(patchID, endCP);
    
    float3 dir = pB - pA;
    float dist = length(dir);
    float3 targetDir = (dist > 0.0001f) ? dir / dist : float3(0, 0, 1);
    
    // Construct an orientation tracking basis (LookAt Matrix transformation)
    float3 localZ = targetDir;
    float3 localX = normalize(cross(abs(localZ.y) < 0.99f ? float3(0, 1, 0) : float3(1, 0, 0), localZ));
    float3 localY = cross(localZ, localX);
    
    // Scale local model Z depth to extend completely to point B
    float3 objectSpacePos = input.pos;
    objectSpacePos.z *= dist; 
    
    // Rotate into world orientation and translate outward to node offset A
    float3 finalWorldPos = pA + 
                           localX * objectSpacePos.x + 
                           localY * objectSpacePos.y + 
                           localZ * objectSpacePos.z;
    
    // Transform directly to final Projection space
    output.pos = mul(float4(finalWorldPos, 1.0f), viewProj);
    return output;
}