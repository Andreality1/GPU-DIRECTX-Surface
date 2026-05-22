// =================================================================================
// CONTROL POINT LINE PIXEL SHADER
// =================================================================================
// This shader runs for every visible pixel on the 3D lattice wireframe segments.
// It outputs a solid, clean, neutral color to prevent visual cluttering.

float4 main() : SV_TARGET
{
    // Returns an unlit soft light grey-white color profile (RGBA)
    // This gives great structural contrast against the dark background.
    return float4(0.75f, 0.75f, 0.75f, 1.0f); 
}