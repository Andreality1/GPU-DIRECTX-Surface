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
            
            // Dynamic adjustment in Projective Space:
            // Extract Cartesian position to apply wave modifications cleanly, then re-multiply
            if (x > 0 && x < 3 && z > 0 && z < 3) {
                float3 cartesianPos = controlPoint.xyz / controlPoint.w;
                cartesianPos.y += sin(u_time * 2.5f + (cartesianPos.x * 1.5f)) * 0.75f;
                controlPoint.xyz = cartesianPos * controlPoint.w;
            }
            
            // Accumulate 4D blended position
            sum4D += controlPoint * bx * bz;
        }
    }
    
    // --- RATIONAL PROJECTION (The Essential Step for Conics) ---
    // Project back into 3D Cartesian space by dividing by accumulated weight (w)
    float3 final3D = sum4D.xyz / sum4D.w;
    
    // Move the patch 4.0 units on X-axis to avoid overlapping
    final3D.x += 4.0f;
    
    // Final output calculation
    output.position = mul(float4(final3D, 1.0f), viewProj);
    output.uv = uv;
    
    return output;
}