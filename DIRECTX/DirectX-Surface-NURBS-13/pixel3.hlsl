struct DS_OUTPUT
{
    float4 position : SV_Position;
    float3 worldPos : POSITION;
    float2 uv : TEXCOORD0;
};

float4 main(DS_OUTPUT input) : SV_TARGET
{
    // Generate a visual wireframe/grid styling based on patch UVs
    float2 grid = abs(frac(input.uv * 10.0f - 0.5f) - 0.5f) / fwidth(input.uv * 10.0f);
    float lineFactor = min(grid.x, grid.y);
    float isEdge = 1.0f - min(lineFactor, 1.0f);

    // Give a nice cyan-blue gradient look based on height and grid coordinates
    float3 surfaceColor = float3(0.1f, 0.4f, 0.8f) + (input.worldPos.y * 0.3f);
    float3 edgeColor = float3(0.5f, 1.0f, 0.9f); // Bright edge accents
    
    float3 finalColor = lerp(surfaceColor, edgeColor, isEdge * 0.4f);

    return float4(finalColor, 1.0f);
}