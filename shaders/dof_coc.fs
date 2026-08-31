#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform float aperture;
uniform float focusDistance;
uniform vec3 viewPos;

void main()
{
    vec3 worldPos = texture(gPosition, TexCoords).rgb;
    float depth = length( worldPos - viewPos );
    float CoC = aperture * ( depth - focusDistance ) / depth;
    CoC = clamp( CoC, 0.0f, 1.0f );

    FragColor = vec4(CoC, 0.0f, 0.0f, 1.0f);
}