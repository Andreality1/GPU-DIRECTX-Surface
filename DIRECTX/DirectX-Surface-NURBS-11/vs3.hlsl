struct VS_INPUT {
    uint v_id : SV_VertexID;
};

struct VS_OUTPUT {
    float4 position : POSITION; // Explicitly float4 to carry coordinates and weights cleanly
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    
    // Deconstruct 16 points into a 4x4 matrix index layout
    uint x = input.v_id % 4;
    uint z = input.v_id / 4;
    
    // Map indices to 3D space Cartesian coordinates
    float3 basePos = float3((float)x * 1.5f - 2.25f, 0.0f, (float)z * 1.5f - 2.25f);
    
    // Define weights to represent conic/rational spline variations
    float weight = 1.0f;
    if ((x == 1 || x == 2) && (z == 1 || z == 2)) {
        weight = 2.0f;       // Inner control weights pulling harder
    } else if ((x == 0 || x == 3) && (z == 0 || z == 3)) {
        weight = 0.7071f;    // 1/sqrt(2) rule weight for circular conic arcs
    }

    // Multiply Cartesian dimensions by weight and assign projective weight to W channel
    output.position = float4(basePos * weight, weight);
    
    return output;
}