#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gSceneColor;

uniform vec3 viewPos;

uniform bool enable;
const float PI = 3.14159265359;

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
        inScatteredLight += transmittanceAcc * scattering *  incomingLight * (1 / (4*PI)) * stepDepth;
        transmittanceAcc *= transmittance;
    }  
    
    vec3 finalColor = inScatteredLight + transmittanceAcc * sceneColor;
    FragColor = vec4(finalColor, 1.0f);
    
   // float transmittance = exp( -density * depth);

 //   vec3 foggedScene = transmittance * sceneColor + ( 1 - transmittance ) * vec3(0.30, 0.36, 0.45);

   // FragColor = vec4(foggedScene, 1.0f);
}