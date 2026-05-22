struct VS_INPUT {
    uint v_id : SV_VertexID;
};

struct VS_OUTPUT {
    float3 position : POSITION;
};

// Simple generation of a 4x4 control point grid based on vertex ID
VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    
    // Calculate row and column indices for a 16-point patch (0 to 15)
    uint x = input.v_id % 4;
    uint z = input.v_id / 4;
    
    // Map indices to 3D space coordinates
    output.position = float3((float)x * 1.5f - 2.25f, 0.0f, (float)z * 1.5f - 2.25f);
    
    return output;
}