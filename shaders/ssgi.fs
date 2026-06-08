#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D texNoise;
uniform sampler2D gSceneColor;

uniform mat4 view;
uniform mat4 projection;

int kernelSize = 64;
int NUM_RAYS = 16;
uniform float bias;
uniform vec3 samples[64];
uniform bool enable = true;
uniform float ssgiIntensity = 1.0;

int stepCount = 32;
float stepDepth = 0.15f;
float thickness = 0.5f;

const vec2 noiseScale = vec2(1600.0/4.0, 900.0/4.0); // screen = 800x600

void main()
{  
    if( !enable )
    {
        FragColor = vec4(0.0f);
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
        vec3 indirect = vec3(0.0f);
        int hits = 0;
        for( int i = 0; i < NUM_RAYS; i++)
        {
            vec3 samplePosTangentSpace = samples[i];
            vec3 rayDirection = normalize(TBN * samplePosTangentSpace);
            vec3 rayOrigin = fragPos + normal * 0.1f;

            for( int i = 1; i < stepCount; i++)
            {
                vec3 currentPos = rayOrigin + rayDirection * stepDepth * i;

                //Change view to UV space.
                vec4 currentPosClipSpace =  projection * vec4(currentPos,1.0f);
                currentPosClipSpace /= currentPosClipSpace.w;
                vec2 uv = currentPosClipSpace.xy * 0.5f + 0.5f;

                if( uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
                {
                    break;
                }

                vec3 fragNewPosWorldSpace = texture(gPosition, uv).rgb;
                vec3 fragNewPosViewSpace = vec3(view * vec4(fragNewPosWorldSpace, 1.0f));

                if( currentPos.z < fragNewPosViewSpace.z && currentPos.z > fragNewPosViewSpace.z - thickness )
                {
                    //hit
                    vec3 hitWorldPos = texture(gPosition, uv).rgb;
                    vec3 hitViewPos = vec3( view * vec4(hitWorldPos, 1.0f));

                    float dist = length( fragPos - hitViewPos );
                    float attenuation = 1.0 / ( 1.0 + dist * dist );

                    vec3 hitNormal = normalize(vec3(view * vec4(texture(gNormal, uv).rgb, 0.0)));
                    float NdotL = max(dot(hitNormal, -rayDirection), 0.0);

                    vec4 texColor = texture(gSceneColor, uv);
                    indirect += min(texColor.rgb, vec3(1.5)) * attenuation * NdotL;
                    hits++;
                    break;
                }
            }
         }

         if( hits > 0)
         {
            indirect /= NUM_RAYS;
         }
         FragColor = vec4(indirect * ssgiIntensity, 1.0f);
     }
}