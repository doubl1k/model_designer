in vec4 objectColor;
in vec3 fragPos;
in vec3 normal;

out vec4 outColor;

uniform vec4 lightColor;
uniform vec3 lightPos;
uniform vec3 cameraPos;
uniform float ambientStrength;
uniform float specularStrength;
uniform float selected;

void main()
{
	vec3 norm = normalize(normal);
	vec3 lightDir = normalize(lightPos - fragPos);
	float diff = max(dot(norm, lightDir), 0.0);

	vec4 ambient = ambientStrength * lightColor;

	vec3 viewDir = normalize(cameraPos - fragPos);
	vec3 reflectDir = reflect(-lightDir, norm);

	float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
	vec4 specular = specularStrength * spec * lightColor;

	vec4 diffuse = diff * lightColor;

	vec4 result = (ambient + diffuse + specular) * objectColor;

	float rim = pow(1.0 - abs(dot(norm, viewDir)), 2.0);
	vec3 highlight = vec3(1.0, 0.65, 0.1);
	result.rgb = mix(result.rgb, highlight, 0.2 * selected) + highlight * rim * 0.7 * selected;

	outColor = vec4(result.rgb, objectColor.a);
}
