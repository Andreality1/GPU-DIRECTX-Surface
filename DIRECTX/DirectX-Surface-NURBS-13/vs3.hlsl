struct VS_INPUT {
    float3 instanceOffset : INSTANCE_OFFSET; // Bound to Input Slot 1 in C++
    uint v_id : SV_VertexID;
};

struct VS_OUTPUT {
    float4 position : POSITION;              // Structural positions + rational weights
    float3 instanceOffset : INSTANCE_OFFSET; // Forwarded to next stages
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    
    uint x = input.v_id % 4;
    uint z = input.v_id / 4;
    
    float3 basePos = float3((float)x * 1.5f - 2.25f, 0.0f, (float)z * 1.5f - 2.25f);
    
    // Rational weights matching controlPointVS and controlPointLineVS perfectly
    float weight = 1.0f;
    if ((x == 1 || x == 2) && (z == 1 || z == 2)) {
        weight = 2.0f;       
    } else if ((x == 0 || x == 3) && (z == 0 || z == 3)) {
        weight = 0.7071f;    
    }

    output.position = float4(basePos * weight, weight);
    output.instanceOffset = input.instanceOffset;
    
    return output;
}