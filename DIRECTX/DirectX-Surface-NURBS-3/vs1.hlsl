cbuffer ShaderData : register(b0) {
    float4x4 viewProj;
    float u_time;
    float3 padding;
};

struct VS_OUT {
    // xyz = Control Point Position, w = Weight
    float4 pos : BEZIER_POS; 
};

VS_OUT main(uint vID : SV_VertexID) {
    VS_OUT o;
    
    // Generate a 4x4 grid of control points (indices 0-15) [cite: 22]
    uint xIndex = vID % 4; // [cite: 22]
    uint zIndex = vID / 4; // [cite: 23]
    
    // Center the grid [cite: 24]
    float x = float(xIndex) - 1.5; // [cite: 23]
    float z = float(zIndex) - 1.5; // [cite: 24]
    
    // Add some dynamic movement to the control points to see the Bezier curve in action [cite: 25]
    float y = sin(u_time + x) * cos(u_time + z) * 0.5; // [cite: 25]
    
    // Control points at the corners stay lower, middle points move more 
    if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
        y += sin(u_time * 2.0) * 0.8; // 
    }

    // Assign a weight to each control point. 
    // Default weight is 1.0 (standard Bezier behaviors).
    float weight = 1.0; 
    
    // Dynamically pulse the weight of the inner control points to demonstrate the rational effect
    if (xIndex > 0 && xIndex < 3 && zIndex > 0 && zIndex < 3) {
        weight = 1.0 + (sin(u_time * 1.5) * 0.5 + 0.5) * 3.0; // Weights will pulse between 1.0 and 4.0
    }

    // Store position and weight together
    o.pos = float4(x, y, z, weight);
    
    return o; // [cite: 28]
}