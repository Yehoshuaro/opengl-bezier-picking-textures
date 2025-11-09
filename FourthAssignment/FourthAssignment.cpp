#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cmath>

using namespace std;

struct ControlPoint { glm::vec3 p; };
struct Vertex { glm::vec3 pos; glm::vec3 normal; glm::vec3 color; };

int windowW = 1024;
int windowH = 768;

float camAngle = 0.0f;
float camRadius = 12.0f;
float camHeight = 4.0f;
bool perspectiveProj = true;
int resolution = 10;
int selected = -1;
bool useFlat = true;

vector<ControlPoint> ctrl(16);
vector<Vertex> mesh;
GLuint meshVAO = 0, meshVBO = 0;
GLuint axesVAO = 0, axesVBO = 0;
GLuint pointsVAO = 0, pointsVBO = 0;
GLuint shaderProgram = 0;

string readFile(const string& path) {
    ifstream in(path);
    if (!in) return string();
    stringstream ss; ss << in.rdbuf();
    return ss.str();
}

GLuint compileProgram(const char* vsrc, const char* fsrc) {
    GLuint v = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(v, 1, &vsrc, nullptr);
    glCompileShader(v);
    GLint ok; glGetShaderiv(v, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[1024]; glGetShaderInfoLog(v, 1024, nullptr, b); cerr << "VS error:\n" << b << "\n"; return 0; }
    GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(f, 1, &fsrc, nullptr);
    glCompileShader(f);
    glGetShaderiv(f, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[1024]; glGetShaderInfoLog(f, 1024, nullptr, b); cerr << "FS error:\n" << b << "\n"; return 0; }
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glBindAttribLocation(p, 0, "aPos");
    glBindAttribLocation(p, 1, "aNormal");
    glBindAttribLocation(p, 2, "aColor");
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char b[1024]; glGetProgramInfoLog(p, 1024, nullptr, b); cerr << "Linker error:\n" << b << "\n"; return 0; }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

float bernstein(int i, float t) {
    float mt = 1.0f - t;
    if (i == 0) return mt * mt * mt;
    if (i == 1) return 3.0f * t * mt * mt;
    if (i == 2) return 3.0f * t * t * mt;
    return t * t * t;
}

float bernsteinD(int i, float t) {
    float mt = 1.0f - t;
    if (i == 0) return -3.0f * mt * mt;
    if (i == 1) return 3.0f * mt * mt - 6.0f * t * mt;
    if (i == 2) return 6.0f * t * mt - 3.0f * t * t;
    return 3.0f * t * t;
}

void evaluatePatch(float u, float v, glm::vec3& out) {
    out = glm::vec3(0.0f);
    for (int i = 0; i < 4; i++) {
        float bu = bernstein(i, u);
        for (int j = 0; j < 4; j++) {
            float bv = bernstein(j, v);
            int idx = j * 4 + i;
            out += (bu * bv) * ctrl[idx].p;
        }
    }
}

glm::vec3 evaluateNormal(float u, float v) {
    glm::vec3 du(0.0f), dv(0.0f);
    for (int i = 0; i < 4; i++) {
        float bu = bernsteinD(i, u);
        for (int j = 0; j < 4; j++) {
            float bv = bernstein(j, v);
            int idx = j * 4 + i;
            du += (bu * bv) * ctrl[idx].p;
        }
    }
    for (int i = 0; i < 4; i++) {
        float bu = bernstein(i, u);
        for (int j = 0; j < 4; j++) {
            float bv = bernsteinD(j, v);
            int idx = j * 4 + i;
            dv += (bu * bv) * ctrl[idx].p;
        }
    }
    glm::vec3 n = glm::cross(du, dv);
    if (glm::length(n) < 1e-6f) return glm::vec3(0, 0, 1);
    return glm::normalize(n);
}

void buildMesh() {
    mesh.clear();
    vector<glm::vec3> positions;
    int R = resolution;
    positions.reserve((R + 1) * (R + 1));
    for (int i = 0; i <= R; i++) {
        float u = float(i) / float(R);
        for (int j = 0; j <= R; j++) {
            float v = float(j) / float(R);
            glm::vec3 p; evaluatePatch(u, v, p);
            positions.push_back(p);
        }
    }
    auto idxAt = [&](int iu, int iv) { return iu * (R + 1) + iv; };
    vector<glm::vec3> faceNormals;
    faceNormals.reserve(R * R * 2);
    vector<pair<int, int>> tris;
    for (int i = 0; i < R; i++) {
        for (int j = 0; j < R; j++) {
            int i0 = idxAt(i, j), i1 = idxAt(i + 1, j), i2 = idxAt(i + 1, j + 1), i3 = idxAt(i, j + 1);
            glm::vec3 p0 = positions[i0], p1 = positions[i1], p2 = positions[i2], p3 = positions[i3];
            glm::vec3 n1 = glm::normalize(glm::cross(p1 - p0, p2 - p0));
            glm::vec3 n2 = glm::normalize(glm::cross(p2 - p0, p3 - p0));
            faceNormals.push_back(n1); tris.emplace_back(i0, i1);
            faceNormals.push_back(n2); tris.emplace_back(i0, i2);
        }
    }
    glm::vec3 lightColor(1.0f);
    glm::vec3 matDiffuse(0.8f, 0.6f, 0.3f);
    glm::vec3 matAmbient(0.2f, 0.2f, 0.2f);
    for (int i = 0; i < R; i++) {
        for (int j = 0; j < R; j++) {
            int i0 = idxAt(i, j), i1 = idxAt(i + 1, j), i2 = idxAt(i + 1, j + 1), i3 = idxAt(i, j + 1);
            glm::vec3 p0 = positions[i0], p1 = positions[i1], p2 = positions[i2], p3 = positions[i3];
            glm::vec3 nA = glm::normalize(glm::cross(p1 - p0, p2 - p0));
            glm::vec3 nB = glm::normalize(glm::cross(p2 - p0, p3 - p0));
            glm::vec3 triNormalA = glm::length(nA) > 0 ? glm::normalize(nA) : glm::vec3(0, 0, 1);
            glm::vec3 triNormalB = glm::length(nB) > 0 ? glm::normalize(nB) : glm::vec3(0, 0, 1);
            glm::vec3 dummyLightPos(0.0f, 0.0f, 0.0f);
            Vertex va; va.pos = p0; va.normal = triNormalA; va.color = glm::vec3(1.0f);
            Vertex vb; vb.pos = p1; vb.normal = triNormalA; vb.color = glm::vec3(1.0f);
            Vertex vc; vc.pos = p2; vc.normal = triNormalA; vc.color = glm::vec3(1.0f);
            mesh.push_back(va); mesh.push_back(vb); mesh.push_back(vc);
            Vertex vd; vd.pos = p0; vd.normal = triNormalB; vd.color = glm::vec3(1.0f);
            Vertex ve; ve.pos = p2; ve.normal = triNormalB; ve.color = glm::vec3(1.0f);
            Vertex vf; vf.pos = p3; vf.normal = triNormalB; vf.color = glm::vec3(1.0f);
            mesh.push_back(vd); mesh.push_back(ve); mesh.push_back(vf);
        }
    }
    if (!useFlat) {
        int P = (R + 1) * (R + 1);
        vector<glm::vec3> accum(P, glm::vec3(0.0f));
        int triCount = mesh.size() / 3;
        for (int i = 0; i < R; i++) {
            for (int j = 0; j < R; j++) {
                int i0 = idxAt(i, j), i1 = idxAt(i + 1, j), i2 = idxAt(i + 1, j + 1), i3 = idxAt(i, j + 1);
                glm::vec3 p0 = positions[i0], p1 = positions[i1], p2 = positions[i2], p3 = positions[i3];
                glm::vec3 n1 = glm::normalize(glm::cross(p1 - p0, p2 - p0));
                glm::vec3 n2 = glm::normalize(glm::cross(p2 - p0, p3 - p0));
                accum[i0] += n1 + n2;
                accum[i1] += n1;
                accum[i2] += n1 + n2;
                accum[i3] += n2;
            }
        }
        for (auto& a : accum) if (glm::length(a) > 0.0001f) a = glm::normalize(a);
        mesh.clear();
        for (int i = 0; i < R; i++) {
            for (int j = 0; j < R; j++) {
                int i0 = idxAt(i, j), i1 = idxAt(i + 1, j), i2 = idxAt(i + 1, j + 1), i3 = idxAt(i, j + 1);
                glm::vec3 p0 = positions[i0], p1 = positions[i1], p2 = positions[i2], p3 = positions[i3];
                glm::vec3 n0 = accum[i0], n1n = accum[i1], n2n = accum[i2], n3n = accum[i3];
                Vertex a{ p0,n0,glm::vec3(1.0f) }; Vertex b{ p1,n1n,glm::vec3(1.0f) }; Vertex c{ p2,n2n,glm::vec3(1.0f) };
                mesh.push_back(a); mesh.push_back(b); mesh.push_back(c);
                Vertex d{ p0,n0,glm::vec3(1.0f) }; Vertex e{ p2,n2n,glm::vec3(1.0f) }; Vertex f{ p3,n3n,glm::vec3(1.0f) };
                mesh.push_back(d); mesh.push_back(e); mesh.push_back(f);
            }
        }
    }
    if (meshVAO == 0) glGenVertexArrays(1, &meshVAO);
    if (meshVBO == 0) glGenBuffers(1, &meshVBO);
    glBindVertexArray(meshVAO);
    glBindBuffer(GL_ARRAY_BUFFER, meshVBO);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(Vertex), mesh.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glBindVertexArray(0);
}

void buildHelpers() {
    float axes[] = {
        0,0,0, 1,0,0,
        0,0,0, 0,1,0,
        0,0,0, 0,0,1
    };
    if (axesVAO == 0) glGenVertexArrays(1, &axesVAO);
    if (axesVBO == 0) glGenBuffers(1, &axesVBO);
    glBindVertexArray(axesVAO);
    glBindBuffer(GL_ARRAY_BUFFER, axesVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(axes), axes, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindVertexArray(0);
    if (pointsVAO == 0) glGenVertexArrays(1, &pointsVAO);
    if (pointsVBO == 0) glGenBuffers(1, &pointsVBO);
    glBindVertexArray(pointsVAO);
    glBindBuffer(GL_ARRAY_BUFFER, pointsVBO);
    vector<glm::vec3> pts; pts.reserve(16);
    for (auto& c : ctrl) pts.push_back(c.p);
    glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(glm::vec3), pts.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindVertexArray(0);
}

void updatePointBuffer() {
    glBindBuffer(GL_ARRAY_BUFFER, pointsVBO);
    vector<glm::vec3> pts; pts.reserve(16);
    for (auto& c : ctrl) pts.push_back(c.p);
    glBufferSubData(GL_ARRAY_BUFFER, 0, pts.size() * sizeof(glm::vec3), pts.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void initDefaultCtrl() {
    vector<float> data = {
        0.0f,0.0f,0.0f,
        2.0f,0.0f,1.5f,
        4.0f,0.0f,2.9f,
        6.0f,0.0f,0.0f,
        0.0f,2.0f,1.1f,
        2.0f,2.0f,3.9f,
        4.0f,2.0f,3.1f,
        6.0f,2.0f,0.7f,
        0.0f,4.0f,-0.5f,
        2.0f,4.0f,2.6f,
        4.0f,4.0f,2.4f,
        6.0f,4.0f,0.4f,
        0.0f,6.0f,0.3f,
        2.0f,6.0f,-1.1f,
        4.0f,6.0f,1.3f,
        6.0f,6.0f,-0.2f
    };
    for (int i = 0; i < 16; i++) ctrl[i].p = glm::vec3(data[3 * i], data[3 * i + 1], data[3 * i + 2]);
}

void framebuffer_size_callback(GLFWwindow*, int w, int h) { windowW = w; windowH = h; glViewport(0, 0, w, h); }

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) camAngle -= 0.02f;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camAngle += 0.02f;
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) camHeight += 0.05f;
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) camHeight -= 0.05f;
    if (glfwGetKey(window, GLFW_KEY_PAGE_UP) == GLFW_PRESS) camRadius += 0.05f;
    if (glfwGetKey(window, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS) camRadius = max(0.1f, camRadius - 0.05f);
    static bool pWas = false, fWas = false, plusWas = false, minusWas = false, rWas = false;
    bool pNow = glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;
    if (pNow && !pWas) { perspectiveProj = !perspectiveProj; }
    pWas = pNow;
    bool fNow = glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS;
    if (fNow && !fWas) { useFlat = !useFlat; buildMesh(); }
    fWas = fNow;
    bool plusNow = glfwGetKey(window, GLFW_KEY_KP_ADD) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS;
    if (plusNow && !plusWas) { resolution = min(60, resolution + 1); buildMesh(); }
    plusWas = plusNow;
    bool minusNow = glfwGetKey(window, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS;
    if (minusNow && !minusWas) { resolution = max(2, resolution - 1); buildMesh(); }
    minusWas = minusNow;
    bool rNow = glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;
    if (rNow && !rWas) { camAngle = 0; camRadius = 12; camHeight = 4; }
    rWas = rNow;
    if (glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS) { static double last = 0; double t = glfwGetTime(); if (t - last > 0.2) { selected = (selected + 1) % 16; last = t; } }
    float step = 0.1f;
    if (selected >= 0) {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) ctrl[selected].p.y += step;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) ctrl[selected].p.y -= step;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) ctrl[selected].p.x -= step;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) ctrl[selected].p.x += step;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) ctrl[selected].p.z += step;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) ctrl[selected].p.z -= step;
        updatePointBuffer();
        buildMesh();
    }
}

int main(int argc, char** argv) {
    if (argc >= 2) {
        ifstream in(argv[1]);
        if (in) {
            vector<float> data;
            while (!in.eof()) {
                float x, y, z; if (!(in >> x >> y >> z)) break;
                data.push_back(x); data.push_back(y); data.push_back(z);
            }
            if (data.size() >= 48) {
                for (int i = 0; i < 16; i++) ctrl[i].p = glm::vec3(data[3 * i], data[3 * i + 1], data[3 * i + 2]);
            }
            else initDefaultCtrl();
        }
        else initDefaultCtrl();
    }
    else initDefaultCtrl();

    if (!glfwInit()) { cerr << "GLFW init failed\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(windowW, windowH, "Bezier Patch - Part1", nullptr, nullptr);
    if (!window) { cerr << "Create window failed\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { cerr << "GLAD init failed\n"; return -1; }
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glEnable(GL_DEPTH_TEST);

    string vsrc = readFile("shaders/vertex.glsl");
    string fsrc = readFile("shaders/fragment.glsl");
    shaderProgram = compileProgram(vsrc.c_str(), fsrc.c_str());
    if (!shaderProgram) { cerr << "Shader compile failed\n"; return -1; }

    buildMesh();
    buildHelpers();

    while (!glfwWindowShouldClose(window)) {
        processInput(window);
        glClearColor(0.09f, 0.09f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float camX = camRadius * cos(camAngle);
        float camY = camHeight;
        float camZ = camRadius * sin(camAngle);
        glm::vec3 eye(camX, camY, camZ);
        glm::vec3 center(3.0f, 3.0f, 0.5f);
        glm::mat4 view = glm::lookAt(eye, center, glm::vec3(0, 1, 0));
        int w, h; glfwGetFramebufferSize(window, &w, &h);
        float aspect = (float)w / (float)h;
        glm::mat4 proj = perspectiveProj ? glm::perspective(glm::radians(45.0f), aspect, 0.1f, 1000.0f) : glm::ortho(-10.0f * aspect, 10.0f * aspect, -10.0f, 10.0f, -1000.0f, 1000.0f);
        glm::mat4 mvp = proj * view * glm::mat4(1.0f);
        glUseProgram(shaderProgram);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uMVP"), 1, GL_FALSE, glm::value_ptr(mvp));
        glUniform3fv(glGetUniformLocation(shaderProgram, "uLightPos"), 1, glm::value_ptr(eye));
        glUniform3f(glGetUniformLocation(shaderProgram, "uLightColor"), 1.0f, 1.0f, 1.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "uMatDiffuse"), 0.8f, 0.6f, 0.3f);
        glUniform1i(glGetUniformLocation(shaderProgram, "uUseFlat"), useFlat ? 1 : 0);
        
        glBindVertexArray(meshVAO);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mesh.size());
        glBindVertexArray(0);

        glUseProgram(shaderProgram);
        glUniform1i(glGetUniformLocation(shaderProgram, "uUseFlat"), 0);
        glBindVertexArray(axesVAO);
        glDisable(GL_DEPTH_TEST);
        glLineWidth(3.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "uMatDiffuse"), 1.0f, 0.0f, 0.0f);
        glDrawArrays(GL_LINES, 0, 2);
        glUniform3f(glGetUniformLocation(shaderProgram, "uMatDiffuse"), 0.0f, 1.0f, 0.0f);
        glDrawArrays(GL_LINES, 2, 2);
        glUniform3f(glGetUniformLocation(shaderProgram, "uMatDiffuse"), 0.0f, 0.0f, 1.0f);
        glDrawArrays(GL_LINES, 4, 2);
        glLineWidth(1.0f);
        glEnable(GL_DEPTH_TEST);
        glBindVertexArray(0);
        glBindVertexArray(pointsVAO);
        glPointSize(8.0f);
        for (int i = 0; i < 16; i++) {
            glm::vec3 p = ctrl[i].p;
            glUniform3f(glGetUniformLocation(shaderProgram, "uMatDiffuse"), (i == selected) ? 1.0f : 1.0f, (i == selected) ? 1.0f : 0.0f, (i == selected) ? 0.0f : 1.0f);
            glDrawArrays(GL_POINTS, i, 1);
        }
        glPointSize(1.0f);
        glBindVertexArray(0);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
