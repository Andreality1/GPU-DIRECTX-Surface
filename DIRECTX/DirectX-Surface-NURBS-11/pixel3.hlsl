cbuffer ShaderData : register(b0) {
    matrix viewProj;
    float u_time;
    float3 padding;
};

struct DS_OUTPUT {
    float4 position : SV_Position;
    float2 uv       : TEXCOORD0;
};

float4 main(DS_OUTPUT input) : SV_TARGET {
    // Generate an animated gradient color palette unique to this patch
    float3 colorA = float3(0.0f, 0.8f, 0.9f); // Cyan
    float3 colorB = float3(0.6f, 0.1f, 0.8f); // Deep Purple
    
    // Blend colors based on UV coordinates and time modulation
    float blendFactor = sin(input.uv.x * 3.1415f + u_time) * 0.5f + 0.5f;
    float3 finalColor = lerp(colorA, colorB, blendFactor * input.uv.y);
    
    // Add a soft grid line overlay effect to clearly observe the patch topology
    float2 grid = abs(frac(input.uv * 10.0f - 0.5f) - 0.5f) / fwidth(input.uv * 10.0f);
    float lineFactor = min(grid.x, grid.y);
    float gridPattern = 1.0f - min(lineFactor, 1.0f);
    
    // Composite grid lines onto the animated surface
    finalColor += float3(0.2f, 0.4f, 0.5f) * gridPattern;
    
    return float4(finalColor, 1.0f);
}