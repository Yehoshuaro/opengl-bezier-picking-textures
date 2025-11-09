
#define _USE_MATH_DEFINES
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>

const int WIDTH = 1200;
const int HEIGHT = 800;
bool antialiasing = false;
bool mousePressed = false;
int lastMouseX = 0, lastMouseY = 0;
float cameraDistance = 12.0f;
float cameraYaw = 0.0f;
float cameraPitch = 0.0f;

const char* vertexShaderSrc = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 model;
uniform mat4 view;
uniform mat4 proj;
uniform mat3 normalMatrix;
out vec3 FragPos;
out vec3 Normal;
void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = normalMatrix * aNormal;
    gl_Position = proj * view * model * vec4(aPos, 1.0);
}
)";

const char* fragmentShaderSrc = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
uniform vec3 objectColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
out vec4 FragColor;
void main() {
    // Ambient
    float ambientStrength = 0.3;
    vec3 ambient = ambientStrength * objectColor;

    // Diffuse
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * objectColor;

    // Specular
    float specularStrength = 0.5;
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = specularStrength * spec * vec3(1.0);

    vec3 result = ambient + diffuse + specular;
    FragColor = vec4(result, 1.0);
}
)";

const char* pickingFragmentSrc = R"(
#version 330 core
uniform vec3 pickingColor;
out vec4 FragColor;
void main() {
    FragColor = vec4(pickingColor, 1.0);
}
)";

struct Mesh {
    std::vector<glm::vec3> vertices, normals;
    std::vector<unsigned int> indices;
    GLuint VAO = 0, VBO[2] = { 0, 0 }, EBO = 0;
    glm::vec3 color;
    glm::vec3 pickingColor;
    glm::vec3 position;
    float rotSpeed = 0.0f;
};

std::vector<Mesh> meshes;
GLuint shaderProgram, pickingProgram;
GLuint fbo, colorTex, depthRbo;

GLuint compileShader(const char* src, GLenum type) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetShaderInfoLog(s, 512, nullptr, log);
        std::cerr << "Shader error:\n" << log << std::endl;
    }
    return s;
}

GLuint makeProgram(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    GLuint v = compileShader(vs, GL_VERTEX_SHADER);
    GLuint f = compileShader(fs, GL_FRAGMENT_SHADER);
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetProgramInfoLog(p, 512, nullptr, log);
        std::cerr << "Link error:\n" << log << std::endl;
    }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

Mesh makeSphere(float r, int slices, int stacks, glm::vec3 pos) {
    Mesh m; m.position = pos;
    for (int i = 0; i <= stacks; ++i) {
        float phi = M_PI * i / stacks;
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * M_PI * j / slices;
            float x = r * sin(phi) * cos(theta);
            float y = r * cos(phi);
            float z = r * sin(phi) * sin(theta);
            m.vertices.push_back(glm::vec3(x, y, z) + pos);
            m.normals.push_back(glm::normalize(glm::vec3(x, y, z)));
        }
    }
    for (int i = 0; i < stacks; ++i) {
        int k1 = i * (slices + 1);
        int k2 = k1 + slices + 1;
        for (int j = 0; j < slices; ++j, ++k1, ++k2) {
            if (i != 0) {
                m.indices.insert(m.indices.end(), { (unsigned)k1, (unsigned)k2, (unsigned)(k1 + 1) });
            }
            if (i != (stacks - 1)) {
                m.indices.insert(m.indices.end(), { (unsigned)k1 + 1, (unsigned)k2, (unsigned)(k2 + 1) });
            }
        }
    }
    return m;
}

Mesh makeTorus(float R, float r, int seg, int sides, glm::vec3 pos) {
    Mesh m; m.position = pos;
    for (int i = 0; i <= seg; ++i) {
        float u = 2.0f * M_PI * i / seg;
        for (int j = 0; j <= sides; ++j) {
            float v = 2.0f * M_PI * j / sides;
            float x = (R + r * cos(v)) * cos(u);
            float y = r * sin(v);
            float z = (R + r * cos(v)) * sin(u);
            m.vertices.push_back(glm::vec3(x, y, z) + pos);
            glm::vec3 center = glm::vec3(R * cos(u), 0, R * sin(u));
            m.normals.push_back(glm::normalize(glm::vec3(x, y, z) + pos - center));
        }
    }
    for (int i = 0; i < seg; ++i) {
        for (int j = 0; j < sides; ++j) {
            int a = i * (sides + 1) + j;
            int b = a + sides + 1;
            m.indices.insert(m.indices.end(), { (unsigned)a, (unsigned)b, (unsigned)(a + 1) });
            m.indices.insert(m.indices.end(), { (unsigned)(a + 1), (unsigned)b, (unsigned)(b + 1) });
        }
    }
    return m;
}

Mesh makeCube(float s, glm::vec3 pos) {
    Mesh m; m.position = pos;
    float h = s / 2.0f;
    glm::vec3 v[8] = {
        {-h,-h,-h}, { h,-h,-h}, { h, h,-h}, {-h, h,-h},
        {-h,-h, h}, { h,-h, h}, { h, h, h}, {-h, h, h}
    };
    for (int i = 0; i < 8; ++i) m.vertices.push_back(v[i] + pos);
    unsigned int faces[36] = {
        0,1,2, 0,2,3,
        5,4,7, 5,7,6,
        4,0,3, 4,3,7,
        1,5,6, 1,6,2,
        4,5,1, 4,1,0,
        3,2,6, 3,6,7
    };
    for (int i = 0; i < 36; i += 3) {
        glm::vec3 a = m.vertices[faces[i]], b = m.vertices[faces[i + 1]], c = m.vertices[faces[i + 2]];
        glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
        m.normals.insert(m.normals.end(), { n,n,n });
        m.indices.insert(m.indices.end(), { faces[i], faces[i + 1], faces[i + 2] });
    }
    return m;
}

void setupMesh(Mesh& m) {
    glGenVertexArrays(1, &m.VAO);
    glGenBuffers(2, m.VBO);
    glGenBuffers(1, &m.EBO);

    glBindVertexArray(m.VAO);

    glBindBuffer(GL_ARRAY_BUFFER, m.VBO[0]);
    glBufferData(GL_ARRAY_BUFFER, m.vertices.size() * sizeof(glm::vec3), m.vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, m.VBO[1]);
    glBufferData(GL_ARRAY_BUFFER, m.normals.size() * sizeof(glm::vec3), m.normals.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.indices.size() * sizeof(unsigned int), m.indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);
}

void setupFBO() {
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &colorTex);
    glBindTexture(GL_TEXTURE_2D, colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, WIDTH, HEIGHT, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);

    glGenRenderbuffers(1, &depthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, WIDTH, HEIGHT);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cerr << "FBO incomplete!\n";
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void render(bool picking = false) {
    glm::mat4 view = glm::mat4(1.0f);
    view = glm::rotate(view, glm::radians(cameraPitch), glm::vec3(1, 0, 0));
    view = glm::rotate(view, glm::radians(cameraYaw), glm::vec3(0, 1, 0));
    view = glm::translate(view, glm::vec3(0, 0, -cameraDistance));

    glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)WIDTH / HEIGHT, 0.1f, 100.0f);

    GLuint prog = picking ? pickingProgram : shaderProgram;
    glUseProgram(prog);
    glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(prog, "proj"), 1, GL_FALSE, glm::value_ptr(proj));

    glm::vec3 lightPos = glm::vec3(0, 0, 0);
    glm::vec3 viewPos = glm::vec3(0, 0, 0);

    if (!picking) {
        glUniform3fv(glGetUniformLocation(prog, "lightPos"), 1, glm::value_ptr(lightPos));
        glUniform3fv(glGetUniformLocation(prog, "viewPos"), 1, glm::value_ptr(viewPos));
    }

    for (auto& m : meshes) {
        glm::mat4 model = glm::translate(glm::mat4(1.0f), m.position);
        model = glm::rotate(model, (float)glfwGetTime() * m.rotSpeed, glm::vec3(0.3f, 1, 0.2f));
        glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(model)));

        glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE, glm::value_ptr(model));
        if (picking) {
            glUniform3fv(glGetUniformLocation(prog, "pickingColor"), 1, glm::value_ptr(m.pickingColor));
        }
        else {
            glUniformMatrix3fv(glGetUniformLocation(prog, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normalMat));
            glUniform3fv(glGetUniformLocation(prog, "objectColor"), 1, glm::value_ptr(m.color));
        }

        glBindVertexArray(m.VAO);
        glDrawElements(GL_TRIANGLES, m.indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
}

void mouse_button(GLFWwindow* win, int btn, int action, int mods) {
    if (btn == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        mousePressed = true;
        double x, y;
        glfwGetCursorPos(win, &x, &y);
        lastMouseX = (int)x;
        lastMouseY = (int)y;

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        render(true);
        unsigned char pixel[3];
        int ix = (int)x;
        int iy = HEIGHT - (int)y;
        glReadPixels(ix, iy, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        glm::vec3 clicked = glm::vec3(pixel[0] / 255.0f, pixel[1] / 255.0f, pixel[2] / 255.0f);
        for (auto& m : meshes) {
            if (glm::length(m.pickingColor - clicked) < 0.1f) {
                m.color = glm::vec3(rand() % 100 / 100.0f, rand() % 100 / 100.0f, rand() % 100 / 100.0f);
                break;
            }
        }
    }
    else {
        mousePressed = false;
    }
}

void cursor_pos(GLFWwindow* win, double x, double y) {
    if (mousePressed) {
        int dx = (int)x - lastMouseX;
        int dy = (int)y - lastMouseY;
        cameraYaw += dx * 0.3f;
        cameraPitch -= dy * 0.3f;
        if (cameraPitch > 89.0f) cameraPitch = 89.0f;
        if (cameraPitch < -89.0f) cameraPitch = -89.0f;
        lastMouseX = (int)x;
        lastMouseY = (int)y;
    }
}

void scroll(GLFWwindow* win, double xoff, double yoff) {
    cameraDistance -= (float)yoff;
    if (cameraDistance < 3.0f) cameraDistance = 3.0f;
    if (cameraDistance > 50.0f) cameraDistance = 50.0f;
}

void key(GLFWwindow* win, int k, int sc, int action, int mods) {
    if (action == GLFW_PRESS) {
        if (k == GLFW_KEY_A) {
            antialiasing = !antialiasing;
            glfwWindowHint(GLFW_SAMPLES, antialiasing ? 4 : 0);
        }
        if (k == GLFW_KEY_R) {
            cameraDistance = 12.0f; cameraYaw = 0; cameraPitch = 0;
        }
        if (k == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(win, GLFW_TRUE);
    }
}

int main() {
    srand(time(nullptr));
    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (antialiasing) glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* win = glfwCreateWindow(WIDTH, HEIGHT, "Assignment 4 - Part 2", nullptr, nullptr);
    if (!win) { glfwTerminate(); return -1; }

    glfwMakeContextCurrent(win);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    glfwSetMouseButtonCallback(win, mouse_button);
    glfwSetCursorPosCallback(win, cursor_pos);
    glfwSetScrollCallback(win, scroll);
    glfwSetKeyCallback(win, key);

    shaderProgram = makeProgram(vertexShaderSrc, fragmentShaderSrc);
    pickingProgram = makeProgram(vertexShaderSrc, pickingFragmentSrc);
    setupFBO();

    meshes = {
        makeSphere(1.5f, 30, 30, glm::vec3(-4, 0, 0)),
        makeTorus(1.8f, 0.6f, 30, 20, glm::vec3(0, 0, 0)),
        makeCube(2.5f, glm::vec3(4.5f, 0, 0))
    };
    meshes[0].color = { 0.9f, 0.3f, 0.3f }; meshes[0].pickingColor = { 1,0,0 }; meshes[0].rotSpeed = 0.5f;
    meshes[1].color = { 0.3f, 0.9f, 0.3f }; meshes[1].pickingColor = { 0,1,0 }; meshes[1].rotSpeed = 0.7f;
    meshes[2].color = { 0.3f, 0.3f, 0.9f }; meshes[2].pickingColor = { 0,0,1 }; meshes[2].rotSpeed = 0.9f;

    for (auto& m : meshes) setupMesh(m);

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.08f, 0.09f, 0.13f, 1.0f);

    while (!glfwWindowShouldClose(win)) {
        if (antialiasing) glEnable(GL_MULTISAMPLE); else glDisable(GL_MULTISAMPLE);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        render(false);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}