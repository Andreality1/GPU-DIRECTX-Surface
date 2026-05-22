struct PS_INPUT
{
    float4 pos : SV_POSITION;
};

float4 main(PS_INPUT input) : SV_TARGET
{
    // Returns a vibrant, unlit solid green (RGBA)
    return float4(0.0f, 1.0f, 0.2f, 1.0f); 
}