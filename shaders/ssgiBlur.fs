#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D ssgiInput;
uniform sampler2D gPosition;
uniform mat4 view;

float getDepth( vec2 uv )
{
    vec3 worldPos = texture( gPosition, uv).rgb;
    return vec3( view * vec4(worldPos, 1.0)).z;
}


void main() 
{
    vec2 texelSize = 1.0 / vec2(textureSize(ssgiInput, 0));
    vec3 result = vec3(0.0f);
    float totalWeight = 0.0f;
    float centerDepth = getDepth( TexCoords );

    for (int x = -2; x <= 2; ++x) 
    {
        for (int y = -2; y <= 2; ++y) 
        {
            vec2 sampleUV = TexCoords + vec2(x, y) * texelSize;

            float spatialWeight = exp(-float(x*x + y*y) * 0.5);

            float sampleDepth = getDepth( sampleUV );
            float depthDiff = abs( centerDepth - sampleDepth );
            float depthWeight = exp(-depthDiff * 10.0);

            float weight = spatialWeight * depthWeight;

            result += texture(ssgiInput, sampleUV).rgb * weight;
            totalWeight += weight;
        }
    }
    FragColor = vec4(result / (totalWeight), 1.0);
}  