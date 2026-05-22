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
    float3 instanceOffset : INSTANCE_OFFSET;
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
    
    float4 sum4D = float4(0.0f, 0.0f, 0.0f, 0.0f);
    
    for (int z = 0; z < 4; ++z) {
        float bz = Bernstein(z, uv.y);
        for (int x = 0; x < 4; ++x) {
            float bx = Bernstein(x, uv.x);
            
            float4 controlPoint = patch[z * 4 + x].position;
            
            // Convert to Cartesian space to calculate synchronized wave animations
            float3 cartesian = controlPoint.xyz / controlPoint.w;
            
            float wavePhase = u_time * 3.0f + ((float)x * 1.5f) + ((float)z * 1.5f);
            cartesian.y += sin(wavePhase) * 1.3f;
            
            // Encode back into Homogeneous space to keep rational curves perfect
            controlPoint.xyz = cartesian * controlPoint.w;
            
            sum4D += controlPoint * bx * bz;
        }
    }
    
    // Rational Projection Division 
    float3 final3D = sum4D.xyz / sum4D.w;
    
    // --- PERFECT COORDINATE ALIGNMENT ---
    // 1. Remove the legacy manual translation: final3D.x += 4.0f;
    // 2. Add the dynamic grid position tracking instance array data directly:
    final3D += patch[0].instanceOffset;
    
    output.position = mul(float4(final3D, 1.0f), viewProj);
    output.uv = uv;
    
    return output;
}