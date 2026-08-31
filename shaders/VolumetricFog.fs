#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gSceneColor;

uniform vec3 viewPos;

//CSM data
uniform float cascadePlaneDistances[16];
uniform mat4 view;
uniform int cascadeCount;
uniform sampler2DArray cascadeShadowMap;
uniform mat4 lightSpaceMatrices[16];

uniform bool enable;
uniform bool enableCSM;
const float PI = 3.14159265359;

float ShadowCalculationCSM( vec3 fragPosWorldSpace )
{
    vec4 fragPosViewSpace = view * vec4(fragPosWorldSpace,1.0f);
    float depthValue = abs(fragPosViewSpace.z);

    int layer = cascadeCount; //default to last cascade
    for( int i = 0; i < cascadeCount; i++)
    {
        if( depthValue < cascadePlaneDistances[i] )
        {
            layer = i;
            break;
        }
    }

    vec4 fragPosLightSpace = lightSpaceMatrices[layer] * vec4(fragPosWorldSpace,1.0f);
    
    // perform perspective divide to clip-space
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;


    float shadowMapDepth = texture(cascadeShadowMap, vec3(projCoords.xy, layer)).r; 

    float currentDepth = projCoords.z;
    if(currentDepth > shadowMapDepth)
    {
        // is in shadow so visibility = 0
        return 0.0f;
    }
    else
    {
        return 1.0f;
    }
}

void main()
{
    if( !enable )
    {
        FragColor = vec4(0.0f);
        return;
    }
    
    vec3 fragPosWorldSpace = texture(gPosition, TexCoords).rgb;
    int stepCount = 16;

    float depth = length( fragPosWorldSpace - viewPos);
    float stepDepth = depth / stepCount;

    vec3 rayDirection = normalize( fragPosWorldSpace - viewPos );
    vec3 sceneColor = texture(gSceneColor, TexCoords).rgb;

    float transmittanceAcc = 1.0f;
    float density = 0.01f;
    float scattering = 0.9 * density;
    vec3 incomingLight = vec3(3.0,3.0,3.0);
    vec3 inScatteredLight = vec3(0.0f);
    for( int index = 0; index < stepCount; index++)
    {
        vec3 rayPos = viewPos + rayDirection * ( index + 0.5 ) * stepDepth;
        float transmittance = exp( -density * stepDepth);
        float visibility = enableCSM ? ShadowCalculationCSM( fragPosWorldSpace ) : 1.0f;
        inScatteredLight += transmittanceAcc * scattering * visibility * incomingLight * (1 / (4*PI)) * stepDepth;
        transmittanceAcc *= transmittance;
    }  
    
    vec3 finalColor = inScatteredLight + transmittanceAcc * sceneColor;
    FragColor = vec4(finalColor, 1.0f);
    
   // float transmittance = exp( -density * depth);

 //   vec3 foggedScene = transmittance * sceneColor + ( 1 - transmittance ) * vec3(0.30, 0.36, 0.45);

   // FragColor = vec4(foggedScene, 1.0f);
}