#version 330 core
out vec4 FragColor;
in vec3 WorldPos;

uniform samplerCube environmentMap;

const float PI = 3.14159265359;
  
void main()
{
	// The world vector acts as the normal of a tangent surface
    // from the origin, aligned to WorldPos. Given this normal, calculate all
    // incoming radiance of the environment. The result of this radiance
    // is the radiance of light coming from -Normal direction, which is what
    // we use in the PBR shader to sample irradiance.
    vec3 normal = normalize(WorldPos);

    vec3 irradiance = vec3(0.0);

    //Just to find vector perpendicular to normal to get ortho axis around normal
    //vec3 up = vec3(0.0,1.0,0.0);
    vec3 up = abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
    vec3 right = normalize(cross( up, normal ));
    up = normalize(cross(normal, right));

    float sampleDelta = 0.05f;
    float nrSample = 0.0f;

    //Go around the sphere ( 360 = 2pi )
    for(float phi = 0.0; phi < 2.0 * PI; phi += sampleDelta)
    {
        for( float theta = 0.0; theta < PI * 0.5; theta += sampleDelta)
        {
           // spherical to cartesian (in tangent space)
           vec3 tangentSample = vec3(sin(theta) * cos(phi),  sin(theta) * sin(phi), cos(theta));

           vec3 sampleVec =  tangentSample.x * right + tangentSample.y * up + tangentSample.z * normal;

           //Note that we scale the sampled color value by cos(theta) due to the light being weaker at larger angles and by sin(theta) to account for the smaller sample areas in the higher hemisphere areas.
           //irradiance += texture(environmentMap, sampleVec).rgb * cos(theta) * sin(theta); 
           vec3 envSample = texture(environmentMap, sampleVec).rgb;
           envSample = min(envSample, vec3(5.0));
           irradiance += envSample * cos(theta) * sin(theta);
           nrSample++;

        }
    }

    irradiance = PI * irradiance * ( 1.0f/nrSample );
    FragColor = vec4(irradiance, 1.0f);

}