cbuffer ShaderData : register(b0) {
    float4x4 viewProj; // [cite: 1]
    float u_time; // [cite: 1]
    float3 padding; // [cite: 1]
};

struct HS_CONSTANT_OUT {
    float Edges[4]  : SV_TessFactor; // [cite: 2]
    float Inside[2] : SV_InsideTessFactor; // [cite: 2]
};

struct HS_OUT {
    float4 pos : BEZIER_POS; // xyz = position, w = weight
};

struct DS_OUT {
    float4 pos      : SV_POSITION; // [cite: 4]
    float2 uv       : TEXCOORD; // [cite: 5]
    float3 normal   : NORMAL; // [cite: 5]
    float3 worldPos : WORLDPOS; // [cite: 5]
};

// Bernstein basis functions for cubic Bezier [cite: 6]
float4 BernsteinBasis(float t) {
    float invT = 1.0 - t; // [cite: 6]
    return float4(
        invT * invT * invT,         // B0(t) [cite: 7]
        3.0 * t * invT * invT,      // B1(t) [cite: 7]
        3.0 * t * t * invT,         // B2(t) [cite: 7]
        t * t * t                   // B3(t) [cite: 7, 8]
    );
}

// Derivative of Bernstein basis functions [cite: 8]
float4 BernsteinBasisDeriv(float t) {
    float invT = 1.0 - t; // [cite: 8]
    return float4(
        -3.0 * invT * invT, // [cite: 9]
        3.0 * invT * invT - 6.0 * t * invT, // [cite: 9]
        6.0 * t * invT - 3.0 * t * t, // [cite: 9]
        3.0 * t * t // [cite: 9]
    );
}

[domain("quad")] // [cite: 10]
DS_OUT main(HS_CONSTANT_OUT input, float2 uv : SV_DomainLocation, const OutputPatch<HS_OUT, 16> patch) { // [cite: 10]
    DS_OUT output; // [cite: 10]

    float4 basisU = BernsteinBasis(uv.x); // [cite: 11]
    float4 basisV = BernsteinBasis(uv.y); // [cite: 11]
    float4 dBasisU = BernsteinBasisDeriv(uv.x); // [cite: 11]
    float4 dBasisV = BernsteinBasisDeriv(uv.y); // [cite: 11]

    // Track numerator (weighted positions) and denominator (sum of weights)
    float3 num = float3(0, 0, 0);
    float  denom = 0.0;

    // Track derivatives for both numerator and denominator
    float3 dNumU = float3(0, 0, 0);
    float3 dNumV = float3(0, 0, 0);
    float  dDenomU = 0.0;
    float  dDenomV = 0.0;

    // Evaluate the rational bicubic surface and its partial derivatives [cite: 13]
    for (int i = 0; i < 4; i++) { // [cite: 13]
        for (int j = 0; j < 4; j++) { // [cite: 13]
            float4 cp = patch[i * 4 + j].pos; // [cite: 13]
            float3 p = cp.xyz;
            float  w = cp.w;

            // Basis combinations
            float bV_bU   = basisV[i] * basisU[j];   // [cite: 14]
            float bV_dbU  = basisV[i] * dBasisU[j];  // [cite: 14]
            float dbV_bU  = dBasisV[i] * basisU[j];  // [cite: 15]

            // Accumulate Position components
            num   += bV_bU * w * p;
            denom += bV_bU * w;

            // Accumulate Tangent U (∂/∂u) components
            dNumU   += bV_dbU * w * p;
            dDenomU += bV_dbU * w;

            // Accumulate Tangent V (∂/∂v) components
            dNumV   += dbV_bU * w * p;
            dDenomV += dbV_bU * w;
        }
    }

    // Final Position: P = N / W
    float3 worldPos = num / denom;

    // Final Tangents via the Quotient Rule: ∂P/∂x = (W * ∂N/∂x - N * ∂W/∂x) / W²
    float3 tangentU = (denom * dNumU - num * dDenomU) / (denom * denom);
    float3 tangentV = (denom * dNumV - num * dDenomV) / (denom * denom);

    output.worldPos = worldPos; // [cite: 16]
    // Normal is the cross product of the calculated rational tangents 
    output.normal = normalize(cross(tangentV, tangentU)); // 
    output.pos = mul(float4(worldPos, 1.0), viewProj); // [cite: 18]
    output.uv = uv; // [cite: 18]
    
    return output; // [cite: 18]
}