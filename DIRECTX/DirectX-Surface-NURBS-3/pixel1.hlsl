// --- CONSTANT BUFFERS ---
cbuffer ShaderData : register(b0) {
    float4x4 viewProj; // Kept for compatibility, though not used in raymarching
    float u_time;
    float3 padding; 
};

// --- STRUCTURES ---
struct PS_INPUT {
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD;
    float3 normal   : NORMAL;
    float3 worldPos : WORLDPOS;
};


float4 main(PS_INPUT input) : SV_TARGET {
    float3 baseColor = float3(0.6, 0.6, 0.6);
    float3 lightDir = normalize(float3(1.0, 1.0, -1.0)); // Directional light
    float3 viewPos = float3(0.0, 0.0, -4.0);           // Camera position from main.cpp
    
    float3 N = normalize(input.normal);
    float3 L = lightDir;
    float3 V = normalize(viewPos - input.worldPos);
    float3 R = reflect(-L, N);

    // Ambient
    float3 ambient = 0.2 * baseColor;

    // Diffuse (Lambertian)
    float diff = saturate(dot(N, L));
    float3 diffuse = diff * baseColor;

    // Specular (Phong)
    float spec = pow(saturate(dot(V, R)), 32.0);
    float3 specular = spec * float3(0.4, 0.4, 0.4); // Subtle white highlight

    float3 finalColor = ambient + diffuse + specular;

    return float4(finalColor, 1.0);
}