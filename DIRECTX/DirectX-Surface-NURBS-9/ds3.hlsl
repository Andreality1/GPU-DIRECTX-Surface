cbuffer ShaderData : register(b0) {
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct HS_CONSTANT_OUTPUT {
    float EdgeTess[4]   : SV_TessFactor;
    float InsideTess[2] : SV_InsideTessFactor;
};

struct HS_OUTPUT {
    float4 position : POSITION;
};

struct DS_OUTPUT {
    float4 position : SV_Position;
    float2 uv       : TEXCOORD0;
};

float Bernstein(int i, float t) {
    if (i == 0) return (1.0f - t) * (1.0f - t) * (1.0f - t);
    if (i == 1) return 3.0f * t * (1.0f - t) * (1.0f - t);
    if (i == 2) return 3.0f * t * t * (1.0f - t);
    if (i == 3) return t * t * t;
    return 0.0f;
}

[domain("quad")]
DS_OUTPUT main(HS_CONSTANT_OUTPUT input, float2 uv : SV_DomainLocation, const OutputPatch<HS_OUTPUT, 16> patch) {
    DS_OUTPUT output;
    
    // Accumulator vector in 4D Homogeneous space (wX, wY, wZ, w)
    float4 sum4D = float4(0.0f, 0.0f, 0.0f, 0.0f);
    
    for (int z = 0; z < 4; ++z) {
        float bz = Bernstein(z, uv.y);
        for (int x = 0; x < 4; ++x) {
            float bx = Bernstein(x, uv.x);
            
            float4 controlPoint = patch[z * 4 + x].position;
            
            // --- ANIMATION CODE REMOVED ---
            // The time-varying 'sin' wave modifier block has been entirely removed from here.
            // This leaves the inner control points exactly where you defined them geometrically.
            
            // Accumulate 4D blended position
            sum4D += controlPoint * bx * bz;
        }
    }
    
    // --- RATIONAL PROJECTION (The Essential Step for Conics) ---
    // Project back into 3D Cartesian space by dividing by accumulated weight (w)
    float3 final3D = sum4D.xyz / sum4D.w;
    
    // Offset translation: Move the object left and down so its 3D center mass 
    // aligns directly with the camera's default look-at axis (0,0)
    final3D.x -= 1.5f;
    final3D.y -= 1.5f;
    
    // Final output calculation using your view-projection matrix
    output.position = mul(float4(final3D, 1.0f), viewProj);
    output.uv = uv;
    
    return output;
}