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
    
    float4 sum4D = float4(0.0f, 0.0f, 0.0f, 0.0f);
    
    for (int z = 0; z < 4; ++z) {
        float bz = Bernstein(z, uv.y);
        for (int x = 0; x < 4; ++x) {
            float bx = Bernstein(x, uv.x);
            
            float4 controlPoint = patch[z * 4 + x].position;
            
            // Convert to Cartesian space to compute clean animation offsets
            float3 cartesian = controlPoint.xyz / controlPoint.w;
            
            // --- AMPLIFIED DEFORMATION LOGIC ---
            // Increased amplitude and combined x/z frequencies to create dramatic rolling ripples
            float wavePhase = u_time * 3.0f + ((float)x * 1.5f) + ((float)z * 1.5f);
            cartesian.y += sin(wavePhase) * 1.3f;
            
            // Re-encode back into homogeneous coordinates
            controlPoint.xyz = cartesian * controlPoint.w;
            
            sum4D += controlPoint * bx * bz;
        }
    }
    
    // Rational Projection Division
    float3 final3D = sum4D.xyz / sum4D.w;
    
    // Viewport layout offset adjustment
    final3D.x += 4.0f;
    
    output.position = mul(float4(final3D, 1.0f), viewProj);
    output.uv = uv;
    
    return output;
}