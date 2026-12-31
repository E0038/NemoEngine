cbuffer Transforms : register(b0)
{
    row_major float4x4 mvp;
};
struct VSOut // VS Output Signature
{
    row_major float4 pos: SV_Position;
    row_major float3 normal: Normal;
    row_major float2 texCoor0 : Texcoord0;
}

VSOut main(float3 position : POSITION, float2 texCoord : TEXCOORD)
{
    VSOut output;
    output.pos = mul(float4(position, 1.0f), mvp);

    output.texCoor0 = texCoord;

    return output;
}