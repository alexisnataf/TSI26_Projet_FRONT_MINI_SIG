#include "osmbasemap.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QOpenGLWidget>
#include <QStandardPaths>
#include <QUrl>

#include <ogr_spatialref.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// Demi-largeur du monde en Web Mercator (EPSG:3857), en mètres
constexpr double kWorld = 20037508.342789244;
// Taille d'un pixel au niveau 0 (tuiles de 256 px), en mètres
constexpr double kRes0 = 2.0 * kWorld / 256.0;
constexpr int kMaxZoom = 19;               // dernier niveau servi par tile.openstreetmap.org
constexpr int kMaxTilesPerView = 80;       // au-delà, on descend d'un niveau de zoom
constexpr int kMaxTextures = 400;          // tuiles gardées sur le GPU
constexpr int kGrid = 8;                   // découpage de chaque tuile (kGrid x kGrid cases)
constexpr int kParentLevels = 4;           // tuiles parentes cherchées pendant un chargement
constexpr qint64 kRetryMs = 30000;         // délai avant de retenter une tuile en échec

const char* kVs = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
uniform mat4 uMvp;
out vec2 vUv;
void main() {
    vUv = aUv;
    gl_Position = uMvp * vec4(aPos, 0.0, 1.0);
}
)";

const char* kFs = R"(
#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
out vec4 FragColor;
void main() {
    FragColor = texture(uTex, vUv);
}
)";

// Lit un SCR et force l'ordre x = est / lon, y = nord / lat
bool readSrs(OGRSpatialReference& srs, const std::string& wkt)
{
    if (wkt.empty() || srs.importFromWkt(wkt.c_str()) != OGRERR_NONE) return false;
    if (srs.IsCompound()) srs.StripVertical();
    srs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    return true;
}

}  // namespace

void OsmBaseMap::CtDeleter::operator()(OGRCoordinateTransformation* ct) const
{
    OGRCoordinateTransformation::DestroyCT(ct);
}

OsmBaseMap::OsmBaseMap(QOpenGLWidget* owner) : QObject(owner), m_owner(owner)
{
    m_net = new QNetworkAccessManager(this);

    // Cache disque : les tuiles déjà vues ne sont pas retéléchargées (règles d'usage d'OSM)
    auto* cache = new QNetworkDiskCache(this);
    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty()) dir = QDir::tempPath() + QStringLiteral("/mini-sig");
    cache->setCacheDirectory(dir + QStringLiteral("/osm-tiles"));
    cache->setMaximumCacheSize(200LL * 1024 * 1024);
    m_net->setCache(cache);

    connect(m_net, &QNetworkAccessManager::finished, this, &OsmBaseMap::onReplyFinished);
}

OsmBaseMap::~OsmBaseMap()
{
    for (QNetworkReply* r : m_pending) {
        r->disconnect(this);
        r->abort();
    }
}

void OsmBaseMap::setTargetCrs(const std::string& wkt)
{
    OGRSpatialReference merc, map;
    merc.importFromEPSG(3857);
    merc.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    m_toMap.reset();
    m_fromMap.reset();
    if (readSrs(map, wkt)) {
        m_toMap.reset(OGRCreateCoordinateTransformation(&merc, &map));
        m_fromMap.reset(OGRCreateCoordinateTransformation(&map, &merc));
    }
    if (!m_toMap || !m_fromMap)
        qWarning() << "Fond OSM : pas de transformation vers le SCR de la carte";

    // Les grilles reprojetées ne sont plus bonnes (les textures, elles, restent valables)
    for (Tile& t : m_tiles) { t.grid.clear(); t.gridOk = false; }
    if (m_owner) m_owner->update();
}

void OsmBaseMap::setVisible(bool visible)
{
    if (m_visible == visible) return;
    m_visible = visible;
    if (m_owner) m_owner->update();
}

void OsmBaseMap::initializeGL()
{
    if (!initializeOpenGLFunctions()) return;
    if (!m_prog.addShaderFromSourceCode(QOpenGLShader::Vertex, kVs) ||
        !m_prog.addShaderFromSourceCode(QOpenGLShader::Fragment, kFs) || !m_prog.link()) {
        qWarning() << "Fond OSM : shaders :" << m_prog.log();
        return;
    }
    m_uMvp = m_prog.uniformLocation("uMvp");
    m_uTex = m_prog.uniformLocation("uTex");

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    m_glReady = true;
}

void OsmBaseMap::releaseGL()
{
    if (!m_glReady) return;
    for (Tile& t : m_tiles)
        if (t.tex) glDeleteTextures(1, &t.tex);
    m_tiles.clear();
    glDeleteBuffers(1, &m_vbo);
    glDeleteVertexArrays(1, &m_vao);
    m_vbo = m_vao = 0;
    m_glReady = false;
}

quint64 OsmBaseMap::key(int z, int x, int y)
{
    return (static_cast<quint64>(z) << 58) | (static_cast<quint64>(x) << 29) | static_cast<quint64>(y);
}

void OsmBaseMap::unpack(quint64 k, int& z, int& x, int& y)
{
    z = static_cast<int>(k >> 58);
    x = static_cast<int>((k >> 29) & 0x1FFFFFFF);
    y = static_cast<int>(k & 0x1FFFFFFF);
}

void OsmBaseMap::request(quint64 k)
{
    if (m_pending.contains(k) || m_ready.contains(k) || m_tiles.contains(k)) return;
    const auto failed = m_failed.constFind(k);
    if (failed != m_failed.constEnd()
        && QDateTime::currentMSecsSinceEpoch() - failed.value() < kRetryMs) return;

    int z, x, y;
    unpack(k, z, x, y);
    QNetworkRequest req(QUrl(QStringLiteral("https://tile.openstreetmap.org/%1/%2/%3.png")
                                 .arg(z).arg(x).arg(y)));
    // Règles d'usage des tuiles OSM : un User-Agent qui identifie l'application
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TSI26-MiniSIG/1.0 (Qt)"));
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = m_net->get(req);
    reply->setProperty("tileKey", QVariant::fromValue(k));
    m_pending.insert(k, reply);
}

void OsmBaseMap::onReplyFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    const quint64 k = reply->property("tileKey").toULongLong();
    m_pending.remove(k);
    if (reply->error() == QNetworkReply::OperationCanceledError) return;   // tuile plus utile

    QImage img;
    if (reply->error() == QNetworkReply::NoError) img.loadFromData(reply->readAll());
    if (img.isNull()) {
        static bool warned = false;
        if (!warned) {
            qWarning() << "Fond OSM : tuile non reçue :" << reply->errorString();
            warned = true;
        }
        m_failed.insert(k, QDateTime::currentMSecsSinceEpoch());
        return;
    }
    m_failed.remove(k);
    m_ready.insert(k, img.convertToFormat(QImage::Format_RGBA8888));
    if (m_owner && m_visible) m_owner->update();
}

bool OsmBaseMap::buildGrid(quint64 k, Tile& t)
{
    if (t.gridOk) return true;
    if (!m_toMap || !t.grid.empty()) return false;   // grille déjà tentée sans succès

    int z, x, y;
    unpack(k, z, x, y);
    const double size = 2.0 * kWorld / static_cast<double>(1 << z);
    const double x0 = -kWorld + x * size;
    const double y0 = kWorld - y * size;            // bord nord de la tuile

    const int n = kGrid + 1;
    std::vector<double> xs(n * n), ys(n * n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            xs[j * n + i] = x0 + size * i / kGrid;
            ys[j * n + i] = y0 - size * j / kGrid;
        }
    std::vector<int> ok(n * n, 0);
    m_toMap->Transform(n * n, xs.data(), ys.data(), nullptr, ok.data());

    t.grid.assign(2 * n * n, 0.0);
    t.gridOk = std::all_of(ok.begin(), ok.end(), [](int v) { return v != 0; });
    for (int i = 0; i < n * n; ++i) {
        t.grid[2 * i] = xs[i];
        t.grid[2 * i + 1] = ys[i];
        if (!std::isfinite(xs[i]) || !std::isfinite(ys[i])) t.gridOk = false;
    }
    return t.gridOk;
}

void OsmBaseMap::uploadReadyImages()
{
    for (auto it = m_ready.begin(); it != m_ready.end(); it = m_ready.erase(it)) {
        const QImage& img = it.value();
        Tile t;
        glGenTextures(1, &t.tex);
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        t.lastUsed = m_frame;
        m_tiles.insert(it.key(), std::move(t));
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OsmBaseMap::evict()
{
    if (m_tiles.size() <= kMaxTextures) return;
    std::vector<std::pair<quint64, quint64>> byAge;      // (dernier usage, clé)
    for (auto it = m_tiles.cbegin(); it != m_tiles.cend(); ++it)
        if (it.value().lastUsed != m_frame) byAge.emplace_back(it.value().lastUsed, it.key());
    std::sort(byAge.begin(), byAge.end());
    for (const auto& e : byAge) {
        if (m_tiles.size() <= kMaxTextures) break;
        Tile& t = m_tiles[e.second];
        if (t.tex) glDeleteTextures(1, &t.tex);
        m_tiles.remove(e.second);
    }
}

void OsmBaseMap::draw(const QMatrix4x4& mvp, double viewCx, double viewCy,
                      const std::vector<std::array<double, 2>>& footprint, double unitsPerPixel)
{
    if (!m_visible || !m_glReady || !m_toMap || !m_fromMap || footprint.empty()) return;
    ++m_frame;
    uploadReadyImages();

    // 1. Taille d'un pixel en Web Mercator au centre de la vue -> niveau de zoom
    double cx[2] = {viewCx, viewCx + 100.0 * unitsPerPixel};
    double cy[2] = {viewCy, viewCy};
    int okc[2] = {0, 0};
    m_fromMap->Transform(2, cx, cy, nullptr, okc);
    if (!okc[0] || !okc[1]) return;
    const double res = std::hypot(cx[1] - cx[0], cy[1] - cy[0]) / 100.0;
    if (!(res > 0.0) || !std::isfinite(res)) return;
    int z = static_cast<int>(std::lround(std::log2(kRes0 / res)));
    z = std::clamp(z, 0, kMaxZoom);

    // 2. Emprise visible en Web Mercator
    std::vector<double> xs, ys;
    for (const auto& p : footprint) { xs.push_back(p[0]); ys.push_back(p[1]); }
    std::vector<int> ok(xs.size(), 0);
    m_fromMap->Transform(static_cast<int>(xs.size()), xs.data(), ys.data(), nullptr, ok.data());
    double minX = std::numeric_limits<double>::max(), minY = minX;
    double maxX = -minX, maxY = -minX;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (!ok[i] || !std::isfinite(xs[i]) || !std::isfinite(ys[i])) continue;
        minX = std::min(minX, xs[i]); maxX = std::max(maxX, xs[i]);
        minY = std::min(minY, ys[i]); maxY = std::max(maxY, ys[i]);
    }
    if (minX > maxX) return;
    minX = std::max(minX, -kWorld); maxX = std::min(maxX, kWorld);
    minY = std::max(minY, -kWorld); maxY = std::min(maxY, kWorld);
    if (minX >= maxX || minY >= maxY) return;

    // 3. Tuiles qui couvrent l'emprise (on descend de niveau s'il y en a trop)
    int tx0 = 0, tx1 = 0, ty0 = 0, ty1 = 0;
    for (;; --z) {
        const int n = 1 << z;
        const double size = 2.0 * kWorld / n;
        tx0 = std::clamp(static_cast<int>(std::floor((minX + kWorld) / size)), 0, n - 1);
        tx1 = std::clamp(static_cast<int>(std::floor((maxX + kWorld) / size)), 0, n - 1);
        ty0 = std::clamp(static_cast<int>(std::floor((kWorld - maxY) / size)), 0, n - 1);
        ty1 = std::clamp(static_cast<int>(std::floor((kWorld - minY) / size)), 0, n - 1);
        if (z == 0 || (tx1 - tx0 + 1) * (ty1 - ty0 + 1) <= kMaxTilesPerView) break;
    }

    // 4. Tuiles à dessiner : chargées, sinon une tuile parente chargée (dessinée en dessous)
    QSet<quint64> wanted;
    std::vector<quint64> parents, tiles;
    QSet<quint64> parentSet;
    for (int ty = ty0; ty <= ty1; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx) {
            const quint64 k = key(z, tx, ty);
            wanted.insert(k);
            if (m_tiles.contains(k)) { tiles.push_back(k); continue; }
            request(k);
            for (int up = 1; up <= kParentLevels && z - up >= 0; ++up) {
                const quint64 pk = key(z - up, tx >> up, ty >> up);
                if (!m_tiles.contains(pk)) continue;
                if (!parentSet.contains(pk)) { parentSet.insert(pk); parents.push_back(pk); }
                break;
            }
        }
    // Téléchargements devenus inutiles (la vue a changé) : abandonnés
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (wanted.contains(it.key())) { ++it; continue; }
        QNetworkReply* r = it.value();
        it = m_pending.erase(it);
        r->abort();
    }
    std::sort(parents.begin(), parents.end(), [](quint64 a, quint64 b) { return (a >> 58) < (b >> 58); });
    std::vector<quint64> order = parents;
    order.insert(order.end(), tiles.begin(), tiles.end());

    // 5. Sommets (relatifs au centre de la vue) : 2 triangles par case de la grille
    const int n = kGrid + 1;
    std::vector<float> verts;
    std::vector<std::pair<GLuint, GLint>> draws;     // (texture, premier sommet)
    verts.reserve(order.size() * kGrid * kGrid * 6 * 4);
    for (quint64 k : order) {
        Tile& t = m_tiles[k];
        t.lastUsed = m_frame;
        if (!buildGrid(k, t)) continue;
        draws.emplace_back(t.tex, static_cast<GLint>(verts.size() / 4));
        auto put = [&](int i, int j) {
            const int v = j * n + i;
            verts.push_back(static_cast<float>(t.grid[2 * v] - viewCx));
            verts.push_back(static_cast<float>(t.grid[2 * v + 1] - viewCy));
            verts.push_back(static_cast<float>(i) / kGrid);
            verts.push_back(static_cast<float>(j) / kGrid);    // v = 0 : bord nord (haut de l'image)
        };
        for (int j = 0; j < kGrid; ++j)
            for (int i = 0; i < kGrid; ++i) {
                put(i, j); put(i + 1, j); put(i + 1, j + 1);
                put(i, j); put(i + 1, j + 1); put(i, j + 1);
            }
    }

    if (!draws.empty()) {
        m_prog.bind();
        m_prog.setUniformValue(m_uMvp, mvp);
        glUniform1i(m_uTex, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
                     verts.data(), GL_STREAM_DRAW);
        const GLsizei perTile = kGrid * kGrid * 6;
        for (const auto& d : draws) {
            glBindTexture(GL_TEXTURE_2D, d.first);
            glDrawArrays(GL_TRIANGLES, d.second, perTile);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);
        m_prog.release();
    }
    evict();
}
