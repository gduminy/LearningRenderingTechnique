#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gSceneColor;
uniform sampler2D gMetallicRoughness;

uniform mat4 view;
uniform mat4 projection;
uniform bool enable = true;

void main()
{
    if( !enable )
    {
        FragColor = vec4(0.0f);
        return;
    }

    float roughness = texture(gMetallicRoughness, TexCoords).g;

    vec4 texColor = vec4(0.0f);
    if( roughness > 0.1 )
    {
        FragColor = vec4(0.0f);
        return;
    }

    vec3 fragPosWorldSpace = texture(gPosition, TexCoords).rgb;
    vec3 fragPosViewSpace = vec3(view * vec4(fragPosWorldSpace,1.0f));

    vec3 normalWorldSpace = texture(gNormal, TexCoords).rgb;
    vec3 normalViewSpace = vec3(view * vec4(normalWorldSpace , 0.0f));

    vec3 reflectDir = reflect(normalize(fragPosViewSpace) , normalize(normalViewSpace));

    int stepCount = 256;
    float stepDepth = 0.15f;
    float thickness = 0.5f;

    vec3 rayorigin = fragPosViewSpace + normalViewSpace * 0.1f;
   
    for( int i = 1; i < stepCount; i++)
    {
        //Trace the ray
        vec3 currentPos = rayorigin + reflectDir * stepDepth * i;

        //Change view to UV space.
        vec4 currentPosClipSpace =  projection * vec4(currentPos,1.0f);
        currentPosClipSpace /= currentPosClipSpace.w;
        vec2 uv = currentPosClipSpace.xy * 0.5f + 0.5f;

        if( uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
        {
            FragColor = vec4(0.0f);
            return;
        }

        vec3 fragNewPosWorldSpace = texture(gPosition, uv).rgb;
        vec3 fragNewPosViewSpace = vec3(view * vec4(fragNewPosWorldSpace,1.0f));

        // Because open GL point to the negative if fragNewPosWorldSpace ( ray ) is more in the negative 
        // than fragPosWorldSpace.z ( scene depth ) it means we are behind something so we hit
        if( currentPos.z < fragNewPosViewSpace.z && currentPos.z > fragNewPosViewSpace.z - thickness )
        {
            //Binary search to have more precise hit
            float low = stepDepth * ( i - 1 );
            float high = stepDepth * i;

            for( int b = 0; b < 8; b++)
            {
                float mid = ( low + high ) * 0.5;
                vec3 midPos = rayorigin + reflectDir * mid;

                vec4 midPosClipSpace =  projection * vec4(midPos,1.0f);
                midPosClipSpace /= midPosClipSpace.w;
                vec2 midPosUV = midPosClipSpace.xy * 0.5f + 0.5f;
                uv = midPosUV;

                vec3 fragMidPosWorldSpace = texture(gPosition, midPosUV).rgb;
                vec3 fragMidPosViewSpace = vec3(view * vec4(fragMidPosWorldSpace, 1.0f));

                if( midPos.z == fragMidPosViewSpace.z)
                {
                    break;
                }

                if( midPos.z < fragMidPosViewSpace.z )
                {
                   high = mid;
                }
                else
                {
                   low = mid;
                }
            }

            
            //hit
            texColor = texture(gSceneColor, uv);
            float metallic = texture(gMetallicRoughness, TexCoords).r;
            float reflStrength = mix(0.04f, 1.0f, metallic) * ( 1.0f - roughness );
            vec3 reflected = texColor.rgb;
            FragColor = vec4(reflected, reflStrength);
            return;
        }
    }

    FragColor = vec4(0.0f);
}