#version 330 core
layout (location = 0) out vec3 gPosition;
layout (location = 1) out vec3 gNormal;
layout (location = 2) out vec4 gAlbedoSpec;
layout (location = 3) out vec4 gMetallicRoughness;
layout (location = 4) out vec3 gGeomNormal;

in vec2 TexCoords;
in vec3 FragPos;
in vec3 Normal;
in vec4 Tangent;
in vec3 Bitangent;


struct Material {
//    vec3 ambient;
    sampler2D texture_diffuse1;
    sampler2D texture_specular1;
    sampler2D texture_normal1;
    sampler2D texture_height1;
    sampler2D texture_metallic1;
    sampler2D texture_emissive1;
 //   vec3 specular;
    float shininess;
}; 
  
uniform Material material;

void main()
{    
    vec4 texColor = texture(material.texture_diffuse1, TexCoords);
    if(texColor.a < 0.1)
    {
      discard;
    }

    // store the fragment position vector in the first gbuffer texture
    gPosition = FragPos;
    // also store the per-fragment normals into the gbuffer
    vec3 norm = texture(material.texture_normal1, TexCoords).rgb;

    norm = normalize(norm * 2.0 - 1.0);  // this normal is in tangent space
    vec3 N = normalize( Normal );
    vec3 T = normalize( Tangent.xyz );

     // Gramm_schmit
     T = normalize(T - N * dot(T, N));

    vec3 B = normalize(Tangent.w * cross(N,T));

    mat3 TBN = mat3(T, B, N);

    vec3 worldNormal = normalize( TBN * norm );

    gNormal = worldNormal;
    gGeomNormal = normalize(Normal);
    // and the diffuse per-fragment color
    gAlbedoSpec.rgb = texColor.rgb;
    // store specular intensity in gAlbedoSpec's alpha component

    vec4 mrSample = texture(material.texture_metallic1, TexCoords);
    gMetallicRoughness.r = mrSample.b;                      // metallic is in B channel (glTF spec)
    gMetallicRoughness.g = max(mrSample.g, 0.1);           // roughness is in G channel; floor prevents perfect-mirror Fresnel artifacts
    gMetallicRoughness.b = 1.0f; // We are doing our own SSAO calculation and not taking into account AO parameter from PBR materials

    gAlbedoSpec.a = material.shininess; //texture(material.texture_specular1, TexCoords).r;
}