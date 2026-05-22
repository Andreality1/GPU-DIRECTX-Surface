struct VS_OUTPUT {
    float4 position : POSITION;
    float3 instanceOffset : INSTANCE_OFFSET;
};

struct HS_CONSTANT_OUTPUT {
    float EdgeTess[4]   : SV_TessFactor;
    float InsideTess[2] : SV_InsideTessFactor;
};

struct HS_OUTPUT {
    float4 position : POSITION;
    float3 instanceOffset : INSTANCE_OFFSET;
};

HS_CONSTANT_OUTPUT ConstantHS() {
    HS_CONSTANT_OUTPUT output;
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
    output.instanceOffset = patch[cpId].instanceOffset;
    return output;
}