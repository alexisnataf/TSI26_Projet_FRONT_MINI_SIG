/*#include <iostream>
#include "export.h"
#include "geoback/version.hpp"
#include <QQuickView>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include "qapplication.h"
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;


    QApplication app(argc, argv);


    MainWindow w;
    w.show();  // Affiche la fenêtre principale
    return app.exec(); // Lance la boucle d'événements

}*/
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "geoback/layer_manager.h"

const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;

uniform mat4 uMVP;
flat out uint vFeatureId;

void main() {
    vFeatureId = aFeatureId;
    gl_Position = uMVP * vec4(aPos.xy, 0.0, 1.0);
}
)";

const char* fs_src = R"(
#version 330 core
flat in uint vFeatureId;
out vec4 FragColor;

uniform int uSelectedId; // -1 si aucune sélection

// Génère une couleur distincte à partir d'un entier
vec3 colorFromId(uint id) {
    float r = fract(sin(float(id) * 12.9898) * 43758.5453);
    float g = fract(sin(float(id) * 78.2330) * 43758.5453);
    float b = fract(sin(float(id) * 39.4250) * 43758.5453);
    return vec3(0.25 + 0.65 * r, 0.25 + 0.65 * g, 0.25 + 0.65 * b);
}

void main() {
    if (int(vFeatureId) == uSelectedId) {
        FragColor = vec4(1.0, 0.85, 0.2, 1.0); // Jaune doré si sélectionné
    } else {
        FragColor = vec4(colorFromId(vFeatureId), 1.0);
    }
}
)";

GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

GLuint createProgram(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    GLuint v = compileShader(GL_VERTEX_SHADER, vs);
    GLuint f = compileShader(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

struct ViewState {
    float cx, cy, w, h;
    double lastX = 0, lastY = 0;
};

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);
        std::cout << "Cursor Position at (" << xpos << " : " << ypos << ")";
    }
}

void setupControls(GLFWwindow* win) {
    glfwSetScrollCallback(win, [](GLFWwindow* w, double, double yoff) {
        ViewState& v = *(ViewState*)glfwGetWindowUserPointer(w);
        float factor = 1.0f / (1.0f + (float)yoff * 0.1f);
        v.w *= factor;
        v.h *= factor;
    });

    glfwSetCursorPosCallback(win, [](GLFWwindow* w, double x, double y) {
        ViewState& v = *(ViewState*)glfwGetWindowUserPointer(w);
        if (glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
            int px, py;
            glfwGetWindowSize(w, &px, &py);
            v.cx -= (float)(x - v.lastX) * v.w / (float)px;
            v.cy += (float)(y - v.lastY) * v.h / (float)py;
        }
        v.lastX = x;
        v.lastY = y;
    });
}

int main() {
    // 1. Charger le shapefile
    GDALAllRegister();
    geoback::LayerManager manager;
    auto p = std::filesystem::current_path() / "regions" / "regions-20180101.shp";
    geoback::LayerId id = manager.importLayer(p.string());
    const geoback::VectorData& layer = manager.getVectorData(id);

    const auto& vertices = layer.polygons.vertices;
    const auto& indices  = layer.polygons.indices;

    if (vertices.empty() || indices.empty()) {
        std::cerr << "Erreur : vertices ou indices vides (indices non triangules par geoback ?).\n";
        return -1;
    }

    // 2. Initialiser GLFW / OpenGL
    if (!glfwInit()) return -1;
    GLFWwindow* win = glfwCreateWindow(1024, 768, "Carte - Polygones pleins", nullptr, nullptr);
    if (!win) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(win);
    glewInit();

    
    GLuint program = createProgram(vs_src, fs_src);
    GLuint uMVP = glGetUniformLocation(program, "uMVP");
    GLuint uSelectedId = glGetUniformLocation(program, "uSelectedId");

    GLuint vao, vboPos, vboId, ebo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vboPos);
    glGenBuffers(1, &vboId);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    // 1. VBO des positions -> location = 0
    glBindBuffer(GL_ARRAY_BUFFER, vboPos);
    glBufferData(GL_ARRAY_BUFFER,
                layer.polygons.vertices.size() * sizeof(float),
                layer.polygons.vertices.data(),
                GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    // 2. VBO des featureIds -> location = 1 (IMPORTANT : glVertexAttribIPointer)
    glBindBuffer(GL_ARRAY_BUFFER, vboId);
    glBufferData(GL_ARRAY_BUFFER,
                layer.polygons.featureIds.size() * sizeof(std::uint32_t),
                layer.polygons.featureIds.data(),
                GL_STATIC_DRAW);
    glVertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(std::uint32_t), nullptr);
    glEnableVertexAttribArray(1);

    // 3. EBO des indices
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                layer.polygons.indices.size() * sizeof(std::uint32_t),
                layer.polygons.indices.data(),
                GL_STATIC_DRAW);

    glBindVertexArray(0);
    // Attribut 0 : position (x, y, z)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    // 4. Caméra orthographique
    float aspect = 1024.0f / 768.0f;
    float w = (float)(layer.extent[2] - layer.extent[0]);
    float h = (float)(layer.extent[3] - layer.extent[1]);
    if (w / h < aspect) w = h * aspect; else h = w / aspect;

    ViewState view = {
        .cx = (float)(layer.extent[0] + layer.extent[2]) / 2.f,
        .cy = (float)(layer.extent[1] + layer.extent[3]) / 2.f,
        .w = w,
        .h = h
    };
    glfwSetWindowUserPointer(win, &view);
    setupControls(win);


    glfwSetMouseButtonCallback(win, mouse_button_callback);

    // 5. Boucle de rendu
    GLsizei indexCount = static_cast<GLsizei>(indices.size());

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glViewport(0, 0, 1024, 768);
        glClearColor(0.1f, 0.1f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(program);

        float mvp[16] = {
            2.f / view.w,  0.f,           0.f,    0.f,
            0.f,           2.f / view.h,  0.f,    0.f,
            0.f,           0.f,          -1.f,    0.f,
            -2.f * view.cx / view.w, -2.f * view.cy / view.h, -0.5f, 1.f
        };
        glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp);
        glUniform1i(uSelectedId, 0); // Passez l'ID d'un polygone (ex: 0, 1...) pour le surligner

        // Un seul appel de rendu pour toute la couche
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    // 6. Nettoyage
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vboPos);
    glDeleteBuffers(1, &vboId);
    glDeleteBuffers(1, &ebo);
    glDeleteProgram(program);
    glfwTerminate();
    return 0;
}