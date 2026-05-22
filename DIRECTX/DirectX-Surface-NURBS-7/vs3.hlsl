struct VS_INPUT {
    uint v_id : SV_VertexID;
};

struct VS_OUTPUT {
    float4 position : POSITION; // Changed to float4 to hold (x*w, y*w, z*w, w)
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    
    uint x = input.v_id % 4;
    uint z = input.v_id / 4;
    
    // Base 3D Position
    float3 basePos = float3((float)x * 1.5f - 2.25f, 0.0f, (float)z * 1.5f - 2.25f);
    
    // Assign weights to control points. 
    // Varying weights allows the surface to warp into exact conic sections.
    float weight = 1.0f;
    if ((x == 1 || x == 2) && (z == 1 || z == 2)) {
        weight = 2.0f; // Increase internal weight to pull the membrane sharply 
    } else if ((x == 0 || x == 3) && (z == 0 || z == 3)) {
        weight = 0.7071f; // Standard weight for generating circular arcs / conics
    }

    // Convert to homogeneous projective space: (X*w, Y*w, Z*w, w)
    output.position = float4(basePos * weight, weight);
    
    return output;
}