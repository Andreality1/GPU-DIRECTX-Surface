cbuffer ShaderData : register(b0) {
    float4x4 viewProj;
    float u_time;
    float3 padding;
};

struct VS_OUT {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD;
};

VS_OUT main(uint vID : SV_VertexID) {
    VS_OUT o;
    uint xIndex = vID % 4;
    uint zIndex = vID / 4;
    
    // Position starts exactly where Patch 1 ends (x = 1.5)
    float x = (float(xIndex) - 1.5) + 3.0; 
    float z = float(zIndex) - 1.5;
    float y = 0.0;

    // Boundary Logic for C0 and C1 continuity
    if (xIndex == 0) {
        // C0: Match the boundary point (x=1.5)
        y = sin(u_time + 1.5) * cos(u_time + z) * 0.5;
    } 
    else if (xIndex == 1) {
        // C1: P2(1) = 2 * Boundary - P1(2)
        // First, calculate what P1(2) was (the point at x=0.5 in Patch 1)
        float y_p1_2 = sin(u_time + 0.5) * cos(u_time + z) * 0.5;
        if (zIndex > 0 && zIndex < 3) {
            y_p1_2 += sin(u_time * 2.0) * 0.8; // Include the dynamic movement from vs1
        }
        
        float y_boundary = sin(u_time + 1.5) * cos(u_time + z) * 0.5;
        y = 2.0 * y_boundary - y_p1_2;
    } 
    else {
        // Standard logic for the rest of the patch (xIndex 2 and 3)
        y = sin(u_time + x) * cos(u_time + z) * 0.5;
        if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
            y += sin(u_time * 2.0) * 0.8;
        }
    }

    o.pos = float4(x, y, z, 1.0);
    o.uv = float2(float(xIndex) / 3.0, float(zIndex) / 3.0);
    
    return o;
}