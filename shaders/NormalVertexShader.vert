in vec3 aPos;
in vec3 aNormal;

out vec4 objectColor;
out vec3 fragPos;
out vec3 normal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

uniform mat3 normalMatrix;
uniform vec4 aColor;

void main()
{
    normal = normalMatrix * aNormal;
    objectColor = aColor;
    fragPos = vec3(model * vec4(aPos, 1.0));

    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
