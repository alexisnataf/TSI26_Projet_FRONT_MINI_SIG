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

struct ViewState {
    float cx, cy, w, h;
    double lastX = 0, lastY = 0;
    double pressX = 0, pressY = 0;
};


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


void screenToWorld(GLFWwindow* win, const ViewState& view,
                   double mouseX, double mouseY,
                   float& worldX, float& worldY) {
    int winW, winH;
    glfwGetWindowSize(win, &winW, &winH);

    // Coordonnées normalisées OpenGL (NDC entre -1 et +1)
    float ndcX = static_cast<float>(2.0 * mouseX / winW - 1.0);
    float ndcY = static_cast<float>(1.0 - 2.0 * mouseY / winH);

    worldX = view.cx + ndcX * (view.w * 0.5f);
    worldY = view.cy + ndcY * (view.h * 0.5f);
}

// Test géométrique rapide (produit vectoriel 2D)
bool pointInTriangle(float px, float py,
                     float ax, float ay,
                     float bx, float by,
                     float cx, float cy) {
    float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
    float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
    float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);

    bool hasNeg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    bool hasPos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
    return !(hasNeg && hasPos);
}

int getPolygonIdAt(const geoback::VectorData& layer, float worldX, float worldY) {
    const auto& verts   = layer.polygons.vertices;
    const auto& indices = layer.polygons.indices;
    const auto& featIds = layer.polygons.featureIds;

    // Parcours de chaque triangle (3 indices par triangle)
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        std::uint32_t i0 = indices[i];
        std::uint32_t i1 = indices[i + 1];
        std::uint32_t i2 = indices[i + 2];

        float ax = verts[i0 * 3], ay = verts[i0 * 3 + 1];
        float bx = verts[i1 * 3], by = verts[i1 * 3 + 1];
        float cx = verts[i2 * 3], cy = verts[i2 * 3 + 1];

        if (pointInTriangle(worldX, worldY, ax, ay, bx, by, cx, cy)) {
            return static_cast<int>(featIds[i0]);
        }
    }

    return -1; // Clic dans le vide (aucun polygone)
}

static double pressX = 0, pressY = 0;
static const double CLICK_THRESHOLD = 5.0;  // pixels


struct AppState {
    ViewState view;              // w, h, cx, cy, lastX, lastY
    //const geoback::VectorData* layer;
    int selectedId = 0;
    double click_x = 0, click_y = 0;
    bool clicked = false;
    double pressX = 0, pressY = 0;
};

static void mouse_callback(GLFWwindow* window, int button, int action, int mods)
{
    AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;

    double mx, my;
    glfwGetCursorPos(window, &mx, &my);

    if (action == GLFW_PRESS) {
        pressX = mx;
        pressY = my;
    }
    else if (action == GLFW_RELEASE) {
        // Clic uniquement si le curseur n'a pas bougé
        double dx = mx - pressX;
        double dy = my - pressY;
        if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
            glfwGetCursorPos(window, &state->click_x, &state->click_y);
            state->clicked = true;
        }
    }
}

void setupControls(GLFWwindow* win) {
    glfwSetScrollCallback(win, [](GLFWwindow* w, double, double yoff) {
    printf("scroll: yoff=%.2f\n", yoff);  // ← si rien ne s'affiche, le callback n'est pas enregistré
    auto& s = *(AppState*)glfwGetWindowUserPointer(w);
    float factor = 1.0f / (1.0f + (float)yoff * 0.1f);
    s.view.w *= factor;
    s.view.h *= factor;
});

    glfwSetCursorPosCallback(win, [](GLFWwindow* w, double x, double y) {
        AppState& s = *(AppState*)glfwGetWindowUserPointer(w);  // ← AppState
        if (glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
            int px, py;
            glfwGetWindowSize(w, &px, &py);
            s.view.cx -= (float)(x - s.view.lastX) * s.view.w / (float)px;
            s.view.cy += (float)(y - s.view.lastY) * s.view.h / (float)py;
        }
        s.view.lastX = x;
        s.view.lastY = y;
    });
    glfwSetMouseButtonCallback(win, mouse_callback);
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

    AppState state;
    state.view.cx = (float)(layer.extent[0] + layer.extent[2]) / 2.f;
    state.view.cy = (float)(layer.extent[1] + layer.extent[3]) / 2.f;
    state.view.w = w;
    state.view.h = h;

    glfwSetWindowUserPointer(win, &state);
    setupControls(win);


    int selectedId = -1;

    // 5. Boucle de rendu
    GLsizei indexCount = static_cast<GLsizei>(indices.size());

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glViewport(0, 0, 1024, 768);
        glClearColor(0.1f, 0.1f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(program);

        float mvp[16] = {
            2.f / state.view.w,  0.f,           0.f,    0.f,
            0.f,           2.f / state.view.h,  0.f,    0.f,
            0.f,           0.f,          -1.f,    0.f,
            -2.f * state.view.cx / state.view.w, -2.f * state.view.cy / state.view.h, -0.5f, 1.f
        };
        glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp);

        if (state.clicked)
        {
            state.clicked = false;
            float wx, wy;
            screenToWorld(win, state.view, state.click_x, state.click_y, wx, wy);
            selectedId = getPolygonIdAt(layer, wx, wy);
        }
        glUniform1i(uSelectedId, selectedId); // Passez l'ID d'un polygone (ex: 0, 1...) pour le surligner
        //std::cout<<selectedId;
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