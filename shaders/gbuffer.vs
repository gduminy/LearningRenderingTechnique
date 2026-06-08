#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec3 aTangent;
layout (location = 4) in vec3 aBitangent; 

out vec3 FragPos;
out vec2 TexCoords;
out vec3 Normal;
out vec4 Tangent;
//out vec3 Bitangent;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0f));

    mat3 normalMatrix = transpose(inverse(mat3(model)));
    vec3 T = normalize(normalMatrix * aTangent);
    vec3 N = normalize(normalMatrix * aNormal);
    T = normalize(T - dot(T, N) * N);

    vec3 B = normalize( normalMatrix * aBitangent);
    float handedness = (dot(cross(N, T), B) < 0.0) ? -1.0 : 1.0; //to know the direction of the bitangent

    TexCoords = aTexCoords;
	gl_Position = projection * view * vec4(FragPos, 1.0f);
    Normal = N;
    Tangent = vec4(T, handedness);
  }
