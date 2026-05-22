struct VS_INPUT {
    uint v_id : SV_VertexID;
};

struct VS_OUTPUT {
    float4 position : POSITION; // Holds homogeneous projective coordinates (x*w, y*w, z*w, w)
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    
    // Decompose 1D vertex ID into 4x4 grid indices
    uint x = input.v_id % 4;
    uint z = input.v_id / 4;
    
    // --- 1. RADIAL RADII WITH COLLAPSED ORIGIN ---
    // Z still controls the radius 'r'. 
    // When z == 0, r becomes 0.0f, collapsing the bottom corner to the origin.
    float r = ((float)z / 3.0f) * 3.0f; // Radius scales from 0.0 to 3.0
    
    float3 basePos = float3(0.0f, 0.0f, 0.0f);
    float weight = 1.0f;
    
    // Exact mathematical constants for a rational cubic 90-degree circle arc
    float sqrt2 = 1.41421356f;
    float midWeight = (1.0f + sqrt2) / 3.0f;       // Exact weight for inner control points (~0.8047)
    float tangentFactor = sqrt2 - 1.0f;            // Exact tangent alignment factor (~0.4142)
    
    // --- 2. LAYOUT PERFECT 90-DEGREE WEDGE ON THE VERTICAL XY PLANE ---
    // Moving the circular arc components into X and Y rotates the entire patch 90 degrees upward.
    // Z is kept flat at 0.0f for base position processing.
    if (x == 0) {
        basePos = float3(r, 0.0f, 0.0f);
        weight  = 1.0f;
    } 
    else if (x == 1) {
        basePos = float3(r, r * tangentFactor, 0.0f);
        weight  = midWeight;
    } 
    else if (x == 2) {
        basePos = float3(r * tangentFactor, r, 0.0f);
        weight  = midWeight;
    } 
    else if (x == 3) {
        basePos = float3(0.0f, r, 0.0f);
        weight  = 1.0f;
    }

    // --- 3. CONVERT TO HOMOGENEOUS PROJECTIVE SPACE ---
    // Pre-multiply coordinates by their conic weights to feed your Domain Shader's
    // rational projection system: sum4D.xyz / sum4D.w
    output.position = float4(basePos * weight, weight);
    
    return output;
}