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
    
    // Generate a 4x4 grid of control points (indices 0-15)
    uint xIndex = vID % 4;
    uint zIndex = vID / 4;
    
    float x = float(xIndex) - 1.5; // Center the grid
    float z = float(zIndex) - 1.5;
    
    // Add some dynamic movement to the control points to see the Bezier curve in action
    float y = sin(u_time + x) * cos(u_time + z) * 0.5;
    
    // Control points at the corners stay lower, middle points move more
    if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
        y += sin(u_time * 2.0) * 0.8;
    }

    o.pos = float4(x, y, z, 1.0);
    o.uv = float2(float(xIndex) / 3.0, float(zIndex) / 3.0);
    
    return o;
}