#version 330 core
in vec3 vPos;
in vec3 vNormal;
in vec3 vColor;
out vec4 FragColor;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uMatDiffuse;
uniform int uUseFlat;
void main(){
    if(uUseFlat==1){
        vec3 col = vColor;
        FragColor = vec4(col,1.0);
        return;
    }
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightPos - vPos);
    float diff = max(dot(N,L), 0.0);
    vec3 diffuse = uLightColor * uMatDiffuse * diff;
    vec3 ambient = 0.2 * uMatDiffuse;
    vec3 color = ambient + diffuse;
    FragColor = vec4(color,1.0);
}
