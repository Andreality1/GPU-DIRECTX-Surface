struct VS_OUTPUT {
    float3 position : POSITION;
};

struct HS_CONSTANT_OUTPUT {
    float EdgeTess[4]   : SV_TessFactor;
    float InsideTess[2] : SV_InsideTessFactor;
};

struct HS_OUTPUT {
    float3 position : POSITION;
};

// Constant function determining patch subdivision density
HS_CONSTANT_OUTPUT ConstantHS() {
    HS_CONSTANT_OUTPUT output;
    
    // Set subdivision quality. Higher numbers = smoother surface.
    float tessFactor = 16.0f; 
    
    output.EdgeTess[0] = tessFactor;
    output.EdgeTess[1] = tessFactor;
    output.EdgeTess[2] = tessFactor;
    output.EdgeTess[3] = tessFactor;
    
    output.InsideTess[0] = tessFactor;
    output.InsideTess[1] = tessFactor;
    
    return output;
}

[domain("quad")]
[partitioning("integer")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(16)]
[patchconstantfunc("ConstantHS")]
HS_OUTPUT main(InputPatch<VS_OUTPUT, 16> patch, uint cpId : SV_OutputControlPointID) {
    HS_OUTPUT output;
    output.position = patch[cpId].position;
    return output;
}