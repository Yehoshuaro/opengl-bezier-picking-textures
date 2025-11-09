#define _USE_MATH_DEFINES
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <string>
#include <sstream>
#include <iostream>

struct Vertex { glm::vec3 pos, norm; };
std::vector<Vertex> mesh;
std::vector<unsigned> indices;

GLFWwindow* g_window = nullptr;
float camDist = 8.0f, camX = 30.0f, camY = 45.0f;
bool leftDown = false;
double mouseX = 0, mouseY = 0;

void loadSMF(const char* data) {
    std::istringstream iss(data);
    std::string line;
    std::vector<glm::vec3> verts;

    while (std::getline(iss, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        char type;
        ls >> type;
        if (type == 'v') {
            glm::vec3 v;
            ls >> v.x >> v.y >> v.z;
            verts.push_back(v);
        }
        else if (type == 'f') {
            unsigned a, b, c;
            ls >> a >> b >> c;
            a--; b--; c--;
            glm::vec3 n = glm::normalize(glm::cross(
                verts[b] - verts[a],
                verts[c] - verts[a]
            ));
            mesh.push_back({ verts[a], n });
            mesh.push_back({ verts[b], n });
            mesh.push_back({ verts[c], n });
            indices.push_back((unsigned)indices.size());
            indices.push_back((unsigned)indices.size() + 1);
            indices.push_back((unsigned)indices.size() + 2);
        }
    }
}

const char* smf_teapot = R"(
# Low-poly Crown (SMF)

# Bottom ring (y = -0.5)
v 1.0 -0.5 0.0
v 0.707 -0.5 0.707
v 0.0 -0.5 1.0
v -0.707 -0.5 0.707
v -1.0 -0.5 0.0
v -0.707 -0.5 -0.707
v 0.0 -0.5 -1.0
v 0.707 -0.5 -0.707

# Upper ring (base of spikes) (y = 0.5)
v 1.0 0.5 0.0
v 0.707 0.5 0.707
v 0.0 0.5 1.0
v -0.707 0.5 0.707
v -1.0 0.5 0.0
v -0.707 0.5 -0.707
v 0.0 0.5 -1.0
v 0.707 0.5 -0.707

# Spike tops (higher points)
v 1.0 1.5 0.0
v 0.0 1.5 1.0
v -1.0 1.5 0.0
v 0.0 1.5 -1.0

# Bottom center
v 0.0 -0.5 0.0

# Sides (bottom to upper ring)
f 1 2 10
f 1 10 9
f 2 3 11
f 2 11 10
f 3 4 12
f 3 12 11
f 4 5 13
f 4 13 12
f 5 6 14
f 5 14 13
f 6 7 15
f 6 15 14
f 7 8 16
f 7 16 15
f 8 1 9
f 8 9 16

# Top spikes
f 9 10 17
f 10 11 18
f 11 12 18
f 12 13 19
f 13 14 19
f 14 15 20
f 15 16 20
f 16 9 17

# Bottom base
f 1 21 2
f 2 21 3
f 3 21 4
f 4 21 5
f 5 21 6
f 6 21 7
f 7 21 8
f 8 21 1
)";

const char* vs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;
out vec3 FragPos;
out vec3 Normal;
uniform mat4 mvp;
uniform mat4 model;
void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNorm;
    gl_Position = mvp * vec4(aPos, 1.0);
}
)";

const char* fs = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
out vec4 FragColor;
uniform vec3 viewPos;

// 3D wood-like procedural texture
vec3 woodTexture(vec3 p) {
    p *= 3.0;
    float rings = length(vec2(p.x, p.z)) * 5.0;
    float noise = sin(p.y * 10.0 + sin(p.x * 4.0) + cos(p.z * 4.0)) * 0.15;
    float grain = fract(rings + noise);
    float dark = smoothstep(0.4, 0.6, grain);
    vec3 lightWood = vec3(0.85, 0.65, 0.30);
    vec3 darkWood  = vec3(0.45, 0.25, 0.10);
    return mix(lightWood, darkWood, dark);
}

void main() {
    vec3 texColor = woodTexture(FragPos);
    vec3 n = normalize(Normal);
    vec3 l = normalize(vec3(2.0, 3.0, 2.0) - FragPos);
    float diff = max(dot(n, l), 0.0);
    vec3 v = normalize(viewPos - FragPos);
    vec3 r = reflect(-l, n);
    float spec = pow(max(dot(v, r), 0.0), 32.0);
    vec3 ambient  = 0.3 * texColor;
    vec3 diffuse  = diff * texColor;
    vec3 specular = 0.4 * spec * vec3(1.0);
    FragColor = vec4(ambient + diffuse + specular, 1.0);
}
)";

void mouse_button_callback(GLFWwindow* window, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        leftDown = (action == GLFW_PRESS);
        if (leftDown) glfwGetCursorPos(window, &mouseX, &mouseY);
    }
}

void cursor_pos_callback(GLFWwindow*, double xpos, double ypos) {
    if (leftDown) {
        camY += (xpos - mouseX) * 0.5f;
        camX -= (ypos - mouseY) * 0.5f;
        if (camX > 89.0f) camX = 89.0f;
        if (camX < -89.0f) camX = -89.0f;
        mouseX = xpos; mouseY = ypos;
    }
}

void scroll_callback(GLFWwindow*, double, double yoff) {
    camDist -= (float)yoff;
    if (camDist < 3.0f) camDist = 3.0f;
    if (camDist > 30.0f) camDist = 30.0f;
}

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    g_window = glfwCreateWindow(1000, 700, "3D Wooden Crown", nullptr, nullptr);
    if (!g_window) { glfwTerminate(); return -1; }

    glfwMakeContextCurrent(g_window);
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);

    loadSMF(smf_teapot);
    if (mesh.empty()) {
        std::cerr << "ERROR: No vertices loaded!\n";
        return -1;
    }

    GLuint vao, vbo, ebo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(Vertex), mesh.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, norm));
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);

    GLuint prog = glCreateProgram();
    GLuint v = glCreateShader(GL_VERTEX_SHADER);
    GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(v, 1, &vs, nullptr); glCompileShader(v);
    glShaderSource(f, 1, &fs, nullptr); glCompileShader(f);
    glAttachShader(prog, v); glAttachShader(prog, f);
    glLinkProgram(prog);
    glDeleteShader(v); glDeleteShader(f);

    glfwSetMouseButtonCallback(g_window, mouse_button_callback);
    glfwSetCursorPosCallback(g_window, cursor_pos_callback);
    glfwSetScrollCallback(g_window, scroll_callback);
    glEnable(GL_DEPTH_TEST);

    glm::mat4 model = glm::scale(glm::mat4(1.0f), glm::vec3(1.5f));

    while (!glfwWindowShouldClose(g_window)) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        float cx = camDist * cos(glm::radians(camY)) * cos(glm::radians(camX));
        float cy = camDist * sin(glm::radians(camX));
        float cz = camDist * sin(glm::radians(camY)) * cos(glm::radians(camX));
        glm::mat4 view = glm::lookAt(glm::vec3(cx, cy, cz), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), 1000.0f / 700.0f, 0.1f, 100.0f);
        glm::mat4 mvp = proj * view * model;

        glUseProgram(prog);
        glUniformMatrix4fv(glGetUniformLocation(prog, "mvp"), 1, GL_FALSE, glm::value_ptr(mvp));
        glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform3f(glGetUniformLocation(prog, "viewPos"), cx, cy, cz);
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glfwSwapBuffers(g_window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
