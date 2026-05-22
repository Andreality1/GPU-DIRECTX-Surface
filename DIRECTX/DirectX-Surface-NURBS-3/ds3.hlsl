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
    float3 position : POSITION;
};

struct DS_OUTPUT {
    float4 position : SV_Position;
    float2 uv       : TEXCOORD0;
};

// 1D Bernstein Polynomial Evaluator for cubic Bezier curves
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
    float3 p = float3(0, 0, 0);
    
    // Evaluate the 2D Bezier surface patch (4x4 control points)
    for (int z = 0; z < 4; ++z) {
        float bz = Bernstein(z, uv.y);
        for (int x = 0; x < 4; ++x) {
            float bx = Bernstein(x, uv.x);
            
            float3 controlPoint = patch[z * 4 + x].position;
            
            // Dynamic adjustment: Apply an animated wave pull to the inner control points
            if (x > 0 && x < 3 && z > 0 && z < 3) {
                controlPoint.y += sin(u_time * 2.5f + (controlPoint.x * 1.5f)) * 0.75f;
            }
            
            p += controlPoint * bx * bz;
        }
    }
    
    // POSITIONING ADJUSTMENT:
    // Move this third surface patch to the right (+4.0 units on X-axis) 
    // so it doesn't overlap or z-fight with your first two surfaces.
    p.x += 4.0f;
    
    output.position = mul(float4(p, 1.0f), viewProj);
    output.uv = uv;
    
    return output;
}