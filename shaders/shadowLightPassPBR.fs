#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 TexCoords;

// texture sampler
//uniform sampler2D texture1;
//uniform sampler2D texture2;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedoSpec;
uniform sampler2D gMetallicRoughness;
uniform sampler2D shadowMap;
uniform samplerCube depthMap;
uniform sampler2D ssao;
uniform samplerCube irradianceMap;
uniform sampler2D gGeomNormal;
uniform samplerCube prefilterMap;
uniform sampler2D brdfLUT;
uniform sampler2DArray cascadeShadowMap;
uniform mat4 lightSpaceMatrices[16];
uniform float cascadePlaneDistances[16];
uniform int cascadeCount;
uniform mat4 view;

uniform vec3 viewPos;
uniform float far_plane;
uniform mat4 lightSpaceMatrix;
uniform bool irradianceEnable;
uniform float iblIntensity;

struct DirLight {
    vec3 position;
    vec3 direction;
  
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};  
uniform DirLight dirLight;

struct PointLight {    
    vec3 position;

    float constant;
    float linear;
    float quadratic;  

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};  
#define NR_POINT_LIGHTS 1  
uniform PointLight pointLights[NR_POINT_LIGHTS];

struct SpotLight {
    vec3 position;
    vec3 direction;
    float cutOff;
    float outerCutOff;
  
    float constant;
    float linear;
    float quadratic;
  
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;       
};
uniform SpotLight spotLight;

const float PI = 3.14159265359;

float ShadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // perform perspective divide to clip-space
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;

    float closestDepth = texture(shadowMap, projCoords.xy).r;  

    float currentDepth = projCoords.z; 
    
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.005);  

    // check whether current frag pos is in shadow
    // float shadow = currentDepth - bias > closestDepth  ? 1.0 : 0.0;
    // PCF
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for(int x = -2; x <= 2; ++x)
    {
        for(int y = -2; y <= 2; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += currentDepth - bias > pcfDepth  ? 1.0 : 0.0;        
        }    
    }
    shadow /= 25.0;

    if(projCoords.z > 1.0)
    {
        shadow = 0.0;
    }

    return shadow;
}

float ShadowCalculationCSM(vec3 fragPosWorldSpace, vec3 normal, vec3 lightDir)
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

    float currentDepth = projCoords.z;
    if (currentDepth > 1.0)
    {
        return 0.0;
    }
    
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.005);  
    bias *= 1 / (cascadePlaneDistances[layer] * 0.5f);

    // check whether current frag pos is in shadow
    // float shadow = currentDepth - bias > closestDepth  ? 1.0 : 0.0;
    // PCF
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(cascadeShadowMap, 0));
    for(int x = -2; x <= 2; ++x)
    {
        for(int y = -2; y <= 2; ++y)
        {
            float pcfDepth = texture(cascadeShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, layer)).r; 
            shadow += currentDepth - bias > pcfDepth  ? 1.0 : 0.0;        
        }    
    }
    shadow /= 25.0;

    if(projCoords.z > 1.0)
    {
        shadow = 0.0;
    }

    return shadow;
}

vec3 sampleOffsetDirections[20] = vec3[]
(
   vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1), 
   vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
   vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
   vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
   vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);   

float ShadowCalculationCubeMap(vec3 fragPos, vec3 lightPos)
{
    vec3 fragToLight = fragPos - lightPos;
    float closestDepth = texture(depthMap, fragToLight).r;
    closestDepth *= far_plane;  
    float currentDepth = length(fragToLight);  

    float shadow = 0.0;
    float bias   = 0.15;
    int samples  = 20;

    float viewDistance = length(viewPos - fragPos);
    float diskRadius = (1.0 + (viewDistance / far_plane)) / 25.0;  
    for(int i = 0; i < samples; ++i)
    {
        float closestDepth = texture(depthMap, fragToLight + sampleOffsetDirections[i] * diskRadius).r;
        closestDepth *= far_plane;   // undo mapping [0;1]
        if(currentDepth - bias > closestDepth)
        {
            shadow += 1.0;
        }
    }
    shadow /= float(samples);  

    // display closestDepth as debug (to visualize depth cubemap)
    //FragColor = vec4(vec3(closestDepth / far_plane), 1.0);  
    return shadow;
}

// calculates the color when using a spot light.

vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, float shininess, vec4 texColor, bool blinn)
{
    vec3 lightDir = normalize(light.position - fragPos);
    // diffuse shading
    float diff = max(dot(normal, lightDir), 0.0);
    // specular shading
    float spec = 0.0f;
    if( blinn )
    {
        vec3 halfwayDir = normalize(lightDir + viewDir);  
        spec = pow(max(dot(normal, halfwayDir), 0.0), 10.0);
    }
    else
    {
        vec3 reflectDir = reflect(-lightDir, normal);
        float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    }

    // attenuation
    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance));    
    // spotlight intensity
    float theta = dot(lightDir, normalize(-light.direction)); 
    float epsilon = light.cutOff - light.outerCutOff;
    float intensity = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);
    // combine results
    vec3 ambient = light.ambient * texColor.rgb;
    vec3 diffuse = light.diffuse * diff * texColor.rgb;
    vec3 specular = light.specular * spec; //* vec3(texture(material.texture_specular1, TexCoords));
    ambient *= attenuation * intensity;
    diffuse *= attenuation * intensity;
    specular *= attenuation * intensity;
    return ( ambient + diffuse + specular );
}

vec3 fresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

//F0 = surface reflection at zero incidence or how much the surface reflects if looking directly at the surface
vec3 fresnelSchlickRoughness( float cosTheta, vec3 F0, float roughness )
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float DistributionGGX(vec3 normal, vec3 halfway, float roughness)
{
    float a      = roughness*roughness;
    float a2     = a*a;
    float NdotH  = max(dot(normal, halfway), 0.0);
    float NdotH2 = NdotH*NdotH;
	
    float num   = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    denom = PI * denom * denom;
	
    return num / denom;
}

float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = (roughness + 1.0);
    float k = (r*r) / 8.0;

    float num   = NdotV;
    float denom = NdotV * (1.0 - k) + k;
	
    return num / denom;
}

float GeometrySmith(vec3 normal, vec3 viewDir, vec3 lightDir, float roughness)
{
    float NdotV = max(dot(normal, viewDir), 0.0);
    float NdotL = max(dot(normal, lightDir), 0.0);
    float ggx2  = GeometrySchlickGGX(NdotV, roughness);
    float ggx1  = GeometrySchlickGGX(NdotL, roughness);
	
    return ggx1 * ggx2;
}

vec3 CalcDirLight(DirLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec4 texColor, vec3 F0, float roughness, float metalness)
{
    //vec3 lightDir = normalize(-light.direction);
    vec3 lightDir = normalize(light.position - fragPos);

    vec3 halfwayDir = normalize(lightDir + viewDir);

    vec3 radiance = light.diffuse;

    // Cook-Torrance BRDF
    float NDF = DistributionGGX(normal, halfwayDir, roughness);   
    float G   = GeometrySmith(normal, viewDir, lightDir, roughness);      
    vec3 F    = fresnelSchlick(max(dot(halfwayDir, viewDir), 0.0), F0);

    vec3 numerator    = NDF * G * F; 
    float denominator = 4.0 * max(dot(normal, viewDir), 0.0) * max(dot(normal, lightDir), 0.0) + 0.0001; // + 0.0001 to prevent divide by zero
    vec3 specular = numerator / denominator;

    vec3 coefSpecular = F;
    vec3 coefDiffuse = vec3(1.0) - coefSpecular;
    coefDiffuse *= 1.0 - metalness;

    float NdotL = max(dot(normal, lightDir), 0.0);        
    vec3 Lo = (coefDiffuse * texColor.rgb / PI + specular) * radiance * NdotL;

    vec4 fragPosLightSpace = lightSpaceMatrix * vec4(fragPos, 1.0);
    //float shadow = ShadowCalculation(fragPosLightSpace, normal, lightDir); 
    float shadow = ShadowCalculationCSM( fragPos, normal, lightDir);

    return (1.0f - shadow) * Lo;
}

vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec4 texColor, vec3 F0, float roughness, float metalness)
{
    vec3 lightDir = normalize(light.position - fragPos);
   
    vec3 halfwayDir = normalize(lightDir + viewDir);  

    // attenuation
    float distance    = length(light.position - fragPos);
    float attenuation = 1.0 / (distance * distance);  
    vec3 radiance = light.diffuse * attenuation;

    // Cook-Torrance BRDF
    float NDF = DistributionGGX(normal, halfwayDir, roughness);   
    float G   = GeometrySmith(normal, viewDir, lightDir, roughness);      
    vec3 F    = fresnelSchlick(max(dot(halfwayDir, viewDir), 0.0), F0);

    vec3 numerator    = NDF * G * F; 
    float denominator = 4.0 * max(dot(normal, viewDir), 0.0) * max(dot(normal, lightDir), 0.0) + 0.0001; // + 0.0001 to prevent divide by zero
    vec3 specular = numerator / denominator;

    vec3 coefSpecular = F;
    vec3 coefDiffuse = vec3(1.0) - coefSpecular;
    coefDiffuse *= 1.0 - metalness;

    float NdotL = max(dot(normal, lightDir), 0.0);        
    vec3 Lo = (coefDiffuse * texColor.rgb / PI + specular) * radiance * NdotL;

    float shadow = ShadowCalculationCubeMap(fragPos, light.position);  
    return (1.0f - shadow) * Lo;
}



void main()
{

    vec4 texColor = texture(gAlbedoSpec, TexCoords);
    float metalness = texture(gMetallicRoughness, TexCoords).r;
    float roughness = texture(gMetallicRoughness, TexCoords).g;
    float ao = texture(gMetallicRoughness, TexCoords).b;

    vec3 fragPos = texture(gPosition, TexCoords).rgb;
    //float shininess = texture(gAlbedoSpec, TexCoords).a;
    float ambiantOcclusion = texture(ssao, TexCoords).r;
    // properties
    vec3 normal = texture(gNormal, TexCoords).rgb;

    vec3 viewDir = normalize(viewPos - fragPos);
    vec3 reflected = reflect( -viewDir, normal);

    // calculate reflectance at normal incidence; if dia-electric (like plastic) use F0 
    // of 0.04 and if it's a metal, use the albedo color as F0 (metallic workflow)    
    vec3 F0 = vec3(0.04); 
    F0 = mix(F0, texColor.rgb, metalness);

    // phase 1: Directional lighting
    vec3 result = CalcDirLight(dirLight, normal, fragPos, viewDir, texColor, F0, roughness, metalness);
    // phase 2: Point lights
    for(int i = 0; i < NR_POINT_LIGHTS; i++)
    {
        result += CalcPointLight(pointLights[i], normal, fragPos, viewDir, texColor, F0, roughness, metalness);  
    }
    // phase 3: Spot light
    //result += CalcSpotLight(spotLight, norm, FragPos, viewDir, blinn);    
    

    vec3 ambient = vec3(0.0);
    if( irradianceEnable )
    {
        vec3 coefSpecular = fresnelSchlickRoughness(max(dot(normal, viewDir), 0.0), F0, roughness);
        vec3 coefDiffuse = 1.0f - coefSpecular;
        coefDiffuse *= 1.0 - metalness;

        vec3 geoNormal = normalize(texture(gGeomNormal, TexCoords).rgb);
        vec3 irradiance = texture(irradianceMap, geoNormal).rgb * iblIntensity;
        irradiance = irradiance / (irradiance + vec3(1.0));
        vec3 diffuse = irradiance * texColor.rgb;
        
        const float MAX_REFLECTION_LOD = 4.0;
        vec3 reflected = reflect( -viewDir, geoNormal);
        vec3 prefilteredColor = textureLod(prefilterMap, reflected,  roughness * MAX_REFLECTION_LOD).rgb;  
        prefilteredColor = prefilteredColor / (prefilteredColor + vec3(1.0));
        prefilteredColor = clamp(prefilteredColor, 0.0, 3.0f);

        vec2 envBRDF  = texture(brdfLUT, vec2(max(dot(normal, viewDir), 0.0), roughness)).rg;
        vec3 specular = prefilteredColor * (F0 * envBRDF.x + envBRDF.y) * iblIntensity;
        
        ambient = ( coefDiffuse * diffuse + specular ) * ao * ambiantOcclusion;
    }
    else
    {
        ambient = vec3(0.03) * texColor.rgb * ao * ambiantOcclusion;
    }
    
    vec3 color = ambient + result;

    FragColor = vec4(color, 1.0);

    float brightness = dot(FragColor.rgb, vec3(0.2126, 0.7152, 0.0722));

    if(brightness > 3.0)
    {
        BrightColor = vec4(FragColor.rgb, 1.0);
    }
    else
    {
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
    }
}