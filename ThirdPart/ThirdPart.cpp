// bezier_texture.cpp
#define _USE_MATH_DEFINES
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <iostream>
#include <cmath>
#include <cstdlib>

const int RES = 12;
const int TEX_SIZE = 64;

// --- Глобальные переменные для колбэков ---
GLFWwindow* g_window = nullptr;
float camDist = 8.0f, camX = 30.0f, camY = 45.0f;
bool leftDown = false;
double mouseX = 0, mouseY = 0;

// --- Контрольные точки ---
glm::vec3 controlPoints[4][4] = {
    {{ -1.5, -1.5, 0.0}, { -0.5, -1.5, 0.5}, {  0.5, -1.5, 0.5}, { 1.5, -1.5, 0.0}},
    {{ -1.5, -0.5, 0.5}, { -0.5, -0.5, 1.2}, {  0.5, -0.5, 1.2}, { 1.5, -0.5, 0.5}},
    {{ -1.5,  0.5, 0.5}, { -0.5,  0.5, 1.2}, {  0.5,  0.5, 1.2}, { 1.5,  0.5, 0.5}},
    {{ -1.5,  1.5, 0.0}, { -0.5,  1.5, 0.5}, {  0.5,  1.5, 0.5}, { 1.5,  1.5, 0.0}}
};

// --- Bezier ---
float B(int i, float t) {
    float t2 = t * t, t3 = t2 * t, mt = 1 - t, mt2 = mt * mt, mt3 = mt2 * mt;
    switch (i) {
    case 0: return mt3;
    case 1: return 3 * t * mt2;
    case 2: return 3 * t2 * mt;
    case 3: return t3;
    }
    return 0;
}

glm::vec3 bezier(float u, float v) {
    glm::vec3 p(0);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            p += controlPoints[i][j] * B(i, u) * B(j, v);
    return p;
}

// --- Текстура ---
void generateCheckerTexture(std::vector<unsigned char>& data) {
    data.resize(TEX_SIZE * TEX_SIZE * 3);
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            int c = ((x / 8) % 2) ^ ((y / 8) % 2);
            int idx = (y * TEX_SIZE + x) * 3;
            data[idx] = data[idx + 1] = data[idx + 2] = c ? 220 : 40;
        }
    }
}

// --- Шейдеры ---
const char* vs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTex;
out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;
uniform mat4 model, view, proj;
void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoord = aTex;
    gl_Position = proj * view * model * vec4(aPos, 1.0);
}
)";

const char* fs = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;
out vec4 FragColor;
uniform sampler2D tex;
uniform vec3 lightPos;
uniform vec3 viewPos;
void main() {
    vec3 texColor = texture(tex, TexCoord).rgb;
    vec3 n = normalize(Normal);
    vec3 l = normalize(lightPos - FragPos);
    float diff = max(dot(n, l), 0.0);
    vec3 v = normalize(viewPos - FragPos);
    vec3 r = reflect(-l, n);
    float spec = pow(max(dot(v, r), 0.0), 32.0);
    vec3 ambient = 0.25 * texColor;
    vec3 diffuse = diff * texColor;
    vec3 specular = 0.5 * spec * vec3(1.0);
    FragColor = vec4(ambient + diffuse + specular, 1.0);
}
)";

// --- Колбэки ---
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        leftDown = (action == GLFW_PRESS);
        if (leftDown) {
            glfwGetCursorPos(window, &mouseX, &mouseY);
        }
    }
}

void cursor_pos_callback(GLFWwindow* window, double xpos, double ypos) {
    if (leftDown) {
        double dx = xpos - mouseX;
        double dy = ypos - mouseY;
        camY += dx * 0.5f;
        camX -= dy * 0.5f;
        if (camX > 89.0f) camX = 89.0f;
        if (camX < -89.0f) camX = -89.0f;
        mouseX = xpos;
        mouseY = ypos;
    }
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    camDist -= (float)yoffset;
    if (camDist < 3.0f) camDist = 3.0f;
    if (camDist > 30.0f) camDist = 30.0f;
}

// --- Основная функция ---
int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    g_window = glfwCreateWindow(1000, 700, "Part 3.1 - Bezier + 2D Texture", nullptr, nullptr);
    if (!g_window) { glfwTerminate(); return -1; }

    glfwMakeContextCurrent(g_window);
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);

    // --- Генерация меша ---
    std::vector<glm::vec3> verts, norms;
    std::vector<glm::vec2> uvs;
    std::vector<unsigned> idx;

    for (int i = 0; i <= RES; ++i) {
        float u = i / (float)RES;
        for (int j = 0; j <= RES; ++j) {
            float v = j / (float)RES;
            glm::vec3 p = bezier(u, v);
            glm::vec3 du = bezier(u + 0.01f, v) - p;
            glm::vec3 dv = bezier(u, v + 0.01f) - p;
            glm::vec3 n = glm::normalize(glm::cross(du, dv));
            verts.push_back(p);
            norms.push_back(n);
            uvs.emplace_back(u, v);
        }
    }

    for (int i = 0; i < RES; ++i) {
        for (int j = 0; j < RES; ++j) {
            unsigned a = static_cast<unsigned>(i * (RES + 1) + j);
            unsigned b = static_cast<unsigned>(a + RES + 1);
            idx.insert(idx.end(), {
                a, b, a + 1,
                a + 1, b, b + 1
                });
        }
    }

    // --- VAO/VBO ---
    GLuint vao, vbo[3], ebo;
    glGenVertexArrays(1, &vao); glGenBuffers(3, vbo); glGenBuffers(1, &ebo);
    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo[0]); glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(glm::vec3), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0); glEnableVertexAttribArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, vbo[1]); glBufferData(GL_ARRAY_BUFFER, norms.size() * sizeof(glm::vec3), norms.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0); glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, vbo[2]); glBufferData(GL_ARRAY_BUFFER, uvs.size() * sizeof(glm::vec2), uvs.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, 0); glEnableVertexAttribArray(2);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);

    // --- Текстура ---
    std::vector<unsigned char> texData;
    generateCheckerTexture(texData);
    GLuint tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, TEX_SIZE, TEX_SIZE, 0, GL_RGB, GL_UNSIGNED_BYTE, texData.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // --- Шейдеры ---
    GLuint prog = glCreateProgram();
    GLuint v = glCreateShader(GL_VERTEX_SHADER);
    GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(v, 1, &vs, nullptr); glCompileShader(v);
    glShaderSource(f, 1, &fs, nullptr); glCompileShader(f);
    glAttachShader(prog, v); glAttachShader(prog, f);
    glLinkProgram(prog);
    glDeleteShader(v); glDeleteShader(f);

    glUseProgram(prog);
    glUniform1i(glGetUniformLocation(prog, "tex"), 0);

    // --- Колбэки ---
    glfwSetMouseButtonCallback(g_window, mouse_button_callback);
    glfwSetCursorPosCallback(g_window, cursor_pos_callback);
    glfwSetScrollCallback(g_window, scroll_callback);

    glEnable(GL_DEPTH_TEST);

    glm::mat4 model = glm::mat4(1.0f);
    glm::mat4 proj = glm::perspective(glm::radians(45.0f), 1000.0f / 700.0f, 0.1f, 100.0f);

    while (!glfwWindowShouldClose(g_window)) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float cx = camDist * cos(glm::radians(camY)) * cos(glm::radians(camX));
        float cy = camDist * sin(glm::radians(camX));
        float cz = camDist * sin(glm::radians(camY)) * cos(glm::radians(camX));
        glm::mat4 view = glm::lookAt(glm::vec3(cx, cy, cz), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));

        glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(prog, "proj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3f(glGetUniformLocation(prog, "lightPos"), cx, cy, cz);
        glUniform3f(glGetUniformLocation(prog, "viewPos"), cx, cy, cz);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(idx.size()), GL_UNSIGNED_INT, 0);

        glfwSwapBuffers(g_window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}