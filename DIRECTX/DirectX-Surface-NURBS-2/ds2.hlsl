cbuffer ShaderData : register(b0) {
    float4x4 viewProj;
    float u_time;
    float3 padding;
};

struct HS_CONSTANT_OUT {
    float Edges[4]  : SV_TessFactor;
    float Inside[2] : SV_InsideTessFactor;
};

struct HS_OUT {
    float3 pos : BEZIER_POS;
};

struct DS_OUT {
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD;
    float3 normal   : NORMAL;
    float3 worldPos : WORLDPOS;
};

// Bernstein basis functions for cubic Bezier
float4 BernsteinBasis(float t) {
    float invT = 1.0 - t;
    return float4(
        invT * invT * invT,         // B0(t)
        3.0 * t * invT * invT,      // B1(t)
        3.0 * t * t * invT,         // B2(t)
        t * t * t                   // B3(t)
    );
}

// Derivative of Bernstein basis functions
float4 BernsteinBasisDeriv(float t) {
    float invT = 1.0 - t;
    return float4(
        -3.0 * invT * invT,
        3.0 * invT * invT - 6.0 * t * invT,
        6.0 * t * invT - 3.0 * t * t,
        3.0 * t * t
    );
}

[domain("quad")]
DS_OUT main(HS_CONSTANT_OUT input, float2 uv : SV_DomainLocation, const OutputPatch<HS_OUT, 16> patch) {
    DS_OUT output;

    float4 basisU = BernsteinBasis(uv.x);
    float4 basisV = BernsteinBasis(uv.y);
    float4 dBasisU = BernsteinBasisDeriv(uv.x);
    float4 dBasisV = BernsteinBasisDeriv(uv.y);

    float3 worldPos = float3(0, 0, 0);
    float3 tangentU = float3(0, 0, 0);
    float3 tangentV = float3(0, 0, 0);

    // Evaluate the bicubic surface and its partial derivatives
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            float3 p = patch[i * 4 + j].pos;
            worldPos += basisV[i] * basisU[j] * p;
            tangentU += basisV[i] * dBasisU[j] * p; // ∂P/∂u
            tangentV += dBasisV[i] * basisU[j] * p; // ∂P/∂v
        }
    }

    output.worldPos = worldPos;
    // Normal is the cross product of the tangents
    output.normal = normalize(cross(tangentV, tangentU));
    output.pos = mul(float4(worldPos, 1.0), viewProj);
    output.uv = uv;
    
    return output;
}