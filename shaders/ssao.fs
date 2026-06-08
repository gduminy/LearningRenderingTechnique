#version 330 core
out float FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D texNoise;

uniform mat4 view;
uniform mat4 projection;

int kernelSize = 64;
uniform float radius;
uniform float bias;
uniform vec3 samples[64];
uniform bool enable;

const vec2 noiseScale = vec2(1600.0/4.0, 900.0/4.0); // screen = 800x600

void main()
{  
    if( !enable )
    {
        FragColor = 1.0f;
    }
    else
    {
        vec3 fragPosWorldPos = texture(gPosition, TexCoords).rgb;
        vec3 fragPos = vec3(view * vec4(fragPosWorldPos,1.0f));

        vec3 normalWorldPos = texture(gNormal, TexCoords).rgb;
        vec3 normal = vec3(view * vec4(normalWorldPos , 0.0f)); //0.0f to only take scale and rotation

        vec3 randomVec = texture(texNoise, TexCoords * noiseScale).xyz;  
        vec3 tangent = normalize( randomVec - normal * dot(randomVec, normal));
        vec3 bitangent = cross(normal, tangent);
        mat3 TBN = mat3(tangent, bitangent, normal);

        float occlusion = 0.0f;
        for( int i = 0; i < kernelSize; i++)
        {
            vec3 samplePosTangentSpace = samples[i];
            vec3 samplePos = TBN * samplePosTangentSpace;
            samplePos = fragPos + samplePos * radius;

            vec4 offset = vec4(samplePos, 1.0f);
            offset = projection * offset; // transform to clip space
            offset.xyz /= offset.w;
            offset.xyz = offset.xyz * 0.5 + 0.5;

            vec3 sampleDepthWorldPos = texture( gPosition, offset.xy).rgb;
            float sampleDepth = vec3(view * vec4(sampleDepthWorldPos,1.0f)).z;
        
            float rangeCheck = smoothstep(0.0, 1.0, radius / abs(fragPos.z - sampleDepth));
            occlusion += (sampleDepth >= samplePos.z + bias ? 1.0f : 0.0f) * rangeCheck; //work because openGL depth is negative.
         }
         occlusion = 1.0 - ( occlusion / kernelSize );
         FragColor = occlusion;
     }
}