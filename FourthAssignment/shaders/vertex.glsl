#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
uniform mat4 uMVP;
out vec3 vPos;
out vec3 vNormal;
out vec3 vColor;
void main(){
    vPos = aPos;
    vNormal = aNormal;
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos,1.0);
}
