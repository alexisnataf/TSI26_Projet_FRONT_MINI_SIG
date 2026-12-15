#include "export.h"
#include "geoback/layer_manager.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

// GDAL : écriture du GeoTIFF et du GML
#include <cpl_conv.h>
#include <cpl_error.h>
#include <cpl_string.h>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#include <algorithm>
#include <vector>

// Fichiers qui composent un shapefile
static const char *const kShpParts[] = {".shp", ".shx", ".dbf", ".prj", ".cpg"};

// Extensions de fichiers que l'export reconnaît
static const QStringList kKnownExts = { ".gml", ".xml", ".shp", ".tif", ".tiff" };

// Retire une extension connue (.gml .xml .shp .tif .tiff) à la fin du nom, s'il y en a une
static QString stripKnownExtension(QString name)
{
    for (const QString &e : kKnownExts) {
        if (name.endsWith(e, Qt::CaseInsensitive)) {
            name.chop(e.size());
            break;
        }
    }
    return name;
}

// Donne au nom une des extensions `accepted` (la première est celle par défaut).
// Une extension d'un AUTRE format (ex. .gml tapé dans la barre Shapefile) est remplacée,
// pas empilée : « x.gml » devient « x.shp », et non « x.gml.shp ».
static QString withExtension(const QString &rawName, const QStringList &accepted)
{
    const QString name = rawName.trimmed();
    for (const QString &e : accepted) {
        if (name.endsWith(e, Qt::CaseInsensitive))
            return name;
    }
    return stripKnownExtension(name) + accepted.first();
}

// Vrai si le chemin désigne un fichier GML (mêmes extensions que l'import : .gml .GML .xml)
static bool isGmlPath(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "gml" || ext == "xml";
}

// Dernier message d'erreur de GDAL, ou `fallback` si GDAL n'a rien dit
static QString gdalMessage(const QString &fallback)
{
    const char *msg = CPLGetLastErrorMsg();
    return (msg && *msg) ? QString::fromUtf8(msg) : fallback;
}

// Vrai si les deux chemins désignent le même fichier (relatif/absolu, majuscules, « ./ »...)
static bool isSameFile(const QString &a, const QString &b)
{
    if (a.isEmpty() || b.isEmpty())
        return false;
    const QFileInfo fa(a), fb(b);
    const QString ca = fa.canonicalFilePath();   // vide si le fichier n'existe pas encore
    const QString cb = fb.canonicalFilePath();
    if (!ca.isEmpty() && !cb.isEmpty())
        return ca == cb;
    return fa.absoluteFilePath() == fb.absoluteFilePath();
}

// Fichiers écrits pour un export GML : le .gml et son schéma .xsd
static QStringList gmlFiles(const QString &gmlPath)
{
    const QFileInfo fi(gmlPath);
    return { gmlPath, fi.absolutePath() + "/" + fi.completeBaseName() + ".xsd" };
}

// Nom de couche valable en XML (le GML s'en sert comme nom de balise) :
// pas d'espace ni de caractère spécial, et pas de chiffre en premier.
static QString xmlName(const QString &name)
{
    QString out;
    for (const QChar &c : name)
        out += (c.isLetterOrNumber() || c == '_' || c == '-') ? c : QChar('_');
    if (out.isEmpty() || out.at(0).isDigit() || out.at(0) == '-')
        out.prepend('_');
    return out;
}

// Si le fichier existe déjà la demande de Le remplacer ? » puis supprime `files`.
// Renvoie false si l'utilisateur refuse il ne faut alors rien écrire
static bool askReplace(QWidget *parent, const QString &path, const QStringList &files)
{
    if (!QFile::exists(path))
        return true;
    const auto answer = QMessageBox::question(parent, "Export",
                                              QString("« %1 » existe déjà. Le remplacer ?").arg(path));
    if (answer != QMessageBox::Yes)
        return false;
    for (const QString &f : files)
        QFile::remove(f);
    return true;
}


// Shapefile (fait par le backend)
bool exportLayerShapefile(geoback::LayerManager &manager, geoback::LayerId id,
                          const QString &path, QString *error)
{
    try {
        manager.exportLayer(id, path.toStdString());
        return true;
    } catch (const std::exception &e) {   // geoback::Error (LayerNotFound, ExportError...)
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
}

// Raster : on écrit un GeoTIFF avec GDAL à partir de l'image en mémoire

bool exportRaster(geoback::LayerManager &manager, geoback::LayerId id,
                  const QString &path, QString *error)
{
    // range le message (si demandé) et renvoie false
    auto fail = [error](const QString &msg) {
        if (error) *error = msg;
        return false;
    };

    try {
        GDALAllRegister();
        CPLErrorReset();

        const geoback::LayerInfo info = manager.getLayerInfo(id);
        if (info.kind != geoback::LayerKind::Raster)
            return fail("cette couche n'est pas un raster");

        // Ne jamais écraser le fichier d'origine
        if (info.source.type == geoback::SourceType::GeoTiffFile &&
            isSameFile(path, QString::fromStdString(info.source.location)))
            return fail("c'est le fichier d'origine de la couche, choisis un autre nom");

        const geoback::RasterData &r = manager.getRasterData(id);

        // Vérifications sur l'image
        const int nb = static_cast<int>(r.pixels.size());   // nombre de bandes
        if (r.width <= 0 || r.height <= 0 || nb == 0)
            return fail("l'image du raster est vide");
        const std::size_t nPixels = static_cast<std::size_t>(r.width) * r.height;
        for (const auto &band : r.pixels) {
            if (band.size() != nPixels)
                return fail("une bande du raster n'a pas la bonne taille");
        }

        // Type de pixel, valeur « sans donnée » et couleurs de chaque bande
        // Pour un GeoTIFF local on reprend ce qu'avait le fichier d'origine
        // Pour une image WMS/WMTS on écrit des octets
        // Sinon (MNT...) des float 32 bits : les pixels sont stockés en float
        struct BandMeta {
            bool hasNoData = false;
            double noData = 0.0;
            GDALColorInterp color = GCI_Undefined;
        };
        std::vector<BandMeta> meta(nb);
        GDALDataType type = GDT_Float32;

        if (info.source.type == geoback::SourceType::GeoTiffFile) {
            GDALDatasetUniquePtr src(GDALDataset::Open(info.source.location.c_str(),
                                                       GDAL_OF_RASTER | GDAL_OF_READONLY));
            if (src && src->GetRasterCount() == nb) {
                type = src->GetRasterBand(1)->GetRasterDataType();
                if (GDALDataTypeIsComplex(type))
                    type = GDT_Float32;   // un complexe ne tient pas dans nos float
                for (int b = 0; b < nb; ++b) {
                    GDALRasterBand *sb = src->GetRasterBand(b + 1);
                    int has = FALSE;
                    const double nd = sb->GetNoDataValue(&has);
                    meta[b].hasNoData = (has != FALSE);
                    meta[b].noData = nd;
                    const GDALColorInterp ci = sb->GetColorInterpretation();
                    meta[b].color = (ci == GCI_PaletteIndex) ? GCI_Undefined : ci;
                }
            }
        } else if (info.source.type == geoback::SourceType::Wms ||
                   info.source.type == geoback::SourceType::Wmts) {
            type = GDT_Byte;
            if (nb == 3 || nb == 4) {
                meta[0].color = GCI_RedBand;
                meta[1].color = GCI_GreenBand;
                meta[2].color = GCI_BlueBand;
                if (nb == 4) meta[3].color = GCI_AlphaBand;
            }
        }

        // --- Position de l'image sur la Terre (géotransformation)
        double gt[6];
        if (r.we_resolution != 0.0 && r.ns_resolution != 0.0) {
            gt[0] = r.x_upper_left;       // x du coin haut-gauche
            gt[1] = r.we_resolution;      // largeur d'un pixel
            gt[2] = r.row_rotation;
            gt[3] = r.y_upper_left;       // y du coin haut-gauche
            gt[4] = r.column_rotation;
            gt[5] = r.ns_resolution;      // hauteur d'un pixel (négative : on descend)
        } else {
            // Secours : on déduit tout de l'emprise
            const double minX = std::min(r.extent[0], r.extent[2]);
            const double maxX = std::max(r.extent[0], r.extent[2]);
            const double minY = std::min(r.extent[1], r.extent[3]);
            const double maxY = std::max(r.extent[1], r.extent[3]);
            gt[0] = minX;  gt[1] = (maxX - minX) / r.width;  gt[2] = 0.0;
            gt[3] = maxY;  gt[4] = 0.0;                      gt[5] = -(maxY - minY) / r.height;
        }

        // Création du fichier
        GDALDriver *driver = GetGDALDriverManager()->GetDriverByName("GTiff");
        if (!driver)
            return fail("pilote GDAL « GTiff » indisponible");

        char **options = nullptr;
        options = CSLSetNameValue(options, "COMPRESS", "DEFLATE");
        options = CSLSetNameValue(options, "BIGTIFF", "IF_SAFER");   // fichier > 4 Go : BigTIFF

        const QByteArray outPath = path.toUtf8();
        GDALDatasetUniquePtr out(driver->Create(outPath.constData(), r.width, r.height, nb,
                                                type, options));
        CSLDestroy(options);
        if (!out)
            return fail("création impossible (" + gdalMessage("?") + ")");

        // En cas de problème en cours d'écriture : on ferme et on retire le fichier à moitié écrit
        auto abort = [&](const QString &msg) {
            out.reset();
            QFile::remove(path);
            return fail(msg);
        };

        out->SetGeoTransform(gt);
        if (!r.crsWkt.empty())
            out->SetProjection(r.crsWkt.c_str());   // système de coordonnées

        for (int b = 0; b < nb; ++b) {
            GDALRasterBand *band = out->GetRasterBand(b + 1);
            if (meta[b].hasNoData)
                band->SetNoDataValue(meta[b].noData);
            if (meta[b].color != GCI_Undefined)
                band->SetColorInterpretation(meta[b].color);

            // Nos pixels sont en float ; GDAL les convertit vers le type du fichier
            // (arrondi et limité à 0..255 pour des octets).
            const CPLErr err = band->RasterIO(GF_Write, 0, 0, r.width, r.height,
                                              const_cast<float *>(r.pixels[b].data()),
                                              r.width, r.height, GDT_Float32, 0, 0);
            if (err != CE_None)
                return abort("écriture de la bande " + QString::number(b + 1) +
                             " impossible (" + gdalMessage("?") + ")");
        }

        if (out->FlushCache() != CE_None)
            return abort("écriture sur le disque impossible (" + gdalMessage("?") + ")");
        out.reset();   // ferme le fichier
        return true;

    } catch (const std::exception &e) {   // geoback::Error (LayerNotFound...)
        return fail(QString::fromUtf8(e.what()));
    }
}


// GML : même méthode que le shapefile du backend
//   - la géométrie est relue dans la source d'origine (double précision, même SCR)
//   - les attributs viennent de la table de la couche

bool exportGml(geoback::LayerManager &manager, geoback::LayerId id,
               const QString &path, QString *error)
{
    // Petit outil : range le message (si demandé) et renvoie false
    auto fail = [error](const QString &msg) {
        if (error) *error = msg;
        return false;
    };

    try {
        GDALAllRegister();
        CPLErrorReset();

        const geoback::LayerInfo info = manager.getLayerInfo(id);
        if (info.kind != geoback::LayerKind::Vector)
            return fail("seules les couches vectorielles s'exportent en GML");

        // Ne jamais écraser le fichier d'origine (ni son schéma .xsd)
        const QString sourcePath = QString::fromStdString(info.source.location);
        for (const QString &f : gmlFiles(path)) {
            if (isSameFile(f, sourcePath))
                return fail("c'est le fichier d'origine de la couche, choisis un autre nom");
        }

        // Si la source est déjà un fichier GML (.gml ou .xml), on copie simplement ce fichier.
        // (Un CityGML est lu par le backend avec son propre lecteur : ses colonnes et ses
        // objets ne sont pas ceux que voit GDAL, on ne peut donc pas le réécrire avec GDAL.)
        if (isGmlPath(sourcePath)) {
            if (QFile::exists(path))
                return fail("le fichier existe déjà");
            QFile src(sourcePath);
            if (!src.copy(path))
                return fail("copie impossible (" + src.errorString() + ")");
            return true;
        }

        const geoback::AttributeTable &table = manager.getVectorData(id).table;

        // Ouverture de la source
        GDALDatasetUniquePtr source(GDALDataset::Open(info.source.location.c_str(),
                                                      GDAL_OF_VECTOR | GDAL_OF_READONLY));
        if (!source)
            return fail("source d'origine illisible : " + sourcePath);
        OGRLayer *sourceLayer = info.source.layerName.empty()
                                    ? source->GetLayer(0)
                                    : source->GetLayerByName(info.source.layerName.c_str());
        if (!sourceLayer)
            return fail("couche absente de la source : " + sourcePath);

        // La table doit toujours décrire la source : mêmes colonnes, une ligne par objet
        OGRFeatureDefn *sourceDefn = sourceLayer->GetLayerDefn();
        bool sameFields = sourceDefn->GetFieldCount() == static_cast<int>(table.fields.size());
        for (int i = 0; sameFields && i < sourceDefn->GetFieldCount(); ++i)
            sameFields = (table.fields[i] == sourceDefn->GetFieldDefn(i)->GetNameRef());
        if (!sameFields)
            return fail("les colonnes de la table ne correspondent plus à la source");
        if (sourceLayer->GetFeatureCount(TRUE) != static_cast<GIntBig>(table.rows.size()))
            return fail("le nombre d'objets de la source a changé depuis l'import");
        for (const auto &row : table.rows) {
            if (row.size() != table.fields.size())
                return fail("une ligne de la table n'a pas le bon nombre de valeurs");
        }

        // Création du fichier GML
        GDALDriver *driver = GetGDALDriverManager()->GetDriverByName("GML");
        if (!driver)
            return fail("pilote GDAL « GML » indisponible");

        const QByteArray outPath = path.toUtf8();
        GDALDatasetUniquePtr out(driver->Create(outPath.constData(), 0, 0, 0, GDT_Unknown, nullptr));
        if (!out)
            return fail("création impossible (" + gdalMessage("?") + ")");

        // En cas de problème : on ferme et on retire les fichiers à moitié écrits
        auto abort = [&](const QString &msg) {
            out.reset();
            for (const QString &f : gmlFiles(path))
                QFile::remove(f);
            return fail(msg);
        };

        const QByteArray layerName = xmlName(QString::fromStdString(info.name)).toUtf8();
        OGRLayer *layer = out->CreateLayer(layerName.constData(), sourceLayer->GetSpatialRef(),
                                           sourceLayer->GetGeomType(), nullptr);
        if (!layer)
            return abort("création de la couche impossible (" + gdalMessage("?") + ")");

        // Colonnes : même définition que la source
        for (int j = 0; j < sourceDefn->GetFieldCount(); ++j) {
            OGRFieldDefn field(sourceDefn->GetFieldDefn(j));
            if (layer->CreateField(&field) != OGRERR_NONE)
                return abort("création de la colonne « " + QString::fromUtf8(field.GetNameRef()) +
                             " » impossible");
        }

        // Objets : géométrie de la source, attributs de la table
        // (même ordre de lecture qu'à l'import)
        sourceLayer->ResetReading();
        std::size_t row = 0;
        for (;;) {
            OGRFeatureUniquePtr sourceFeature(sourceLayer->GetNextFeature());
            if (!sourceFeature)
                break;   // plus d'objets
            if (row >= table.rows.size())
                return abort("la source contient plus d'objets que la table");

            OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
            feature->SetGeometry(sourceFeature->GetGeometryRef());   // copie
            const auto &values = table.rows[row];
            for (std::size_t j = 0; j < values.size(); ++j) {
                const int field = static_cast<int>(j);
                if (values[j].empty())
                    feature->SetFieldNull(field);   // NULL plutôt que "" (qui deviendrait 0 pour un nombre)
                else
                    feature->SetField(field, values[j].c_str());
            }
            if (layer->CreateFeature(feature.get()) != OGRERR_NONE)
                return abort("écriture de l'objet " + QString::number(row) + " impossible (" +
                             gdalMessage("?") + ")");
            ++row;
        }

        out.reset();   // la fermeture est le moment où GDAL termine le .gml et écrit le .xsd
        if (QFileInfo(path).size() == 0)
            return abort("le fichier GML est vide");
        return true;

    } catch (const std::exception &e) {   // geoback::Error (LayerNotFound...)
        return fail(QString::fromUtf8(e.what()));
    }
}



// Fenêtre d'export

ExportWindow::ExportWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Exporter");
    resize(525, 360);

    auto *central = new QWidget(this);
    setCentralWidget(central);

    // Couche à exporter
    auto *groupLayer = new QGroupBox("Couche", central);
    auto *formLayer = new QFormLayout(groupLayer);
    m_comboLayer = new QComboBox;
    formLayer->addRow("Couche à exporter", m_comboLayer);

    // Destination
    auto *groupDestination = new QGroupBox("Destination", central);
    auto *gridDestination = new QGridLayout(groupDestination);
    auto *labelDirectory = new QLabel("Dossier de sortie");
    m_lineEditDirectory = new QLineEdit(QDir::homePath());
    m_toolButtonBrowse = new QToolButton;
    m_toolButtonBrowse->setText("Parcourir…");
    gridDestination->addWidget(labelDirectory, 0, 0);
    gridDestination->addWidget(m_lineEditDirectory, 0, 1);
    gridDestination->addWidget(m_toolButtonBrowse, 0, 2);

    // Shapefile
    m_groupShp = new QGroupBox("Exporter en Shapefile (.shp)", central);
    m_groupShp->setCheckable(true);
    m_groupShp->setChecked(true);
    auto *formShp = new QFormLayout(m_groupShp);
    m_lineEditShp = new QLineEdit("vue.shp");
    formShp->addRow("Nom du fichier", m_lineEditShp);

    // Raster
    m_groupRaster = new QGroupBox("Exporter en raster (GeoTIFF)", central);
    m_groupRaster->setCheckable(true);
    m_groupRaster->setChecked(false);
    auto *formRaster = new QFormLayout(m_groupRaster);
    m_lineEditRaster = new QLineEdit("vue.tif");
    formRaster->addRow("Nom du fichier", m_lineEditRaster);

    // GML
    m_groupGml = new QGroupBox("Exporter en GML (.gml .GML .xml)", central);
    m_groupGml->setCheckable(true);
    m_groupGml->setChecked(false);
    auto *formGml = new QFormLayout(m_groupGml);
    m_lineEditGml = new QLineEdit("vue.gml");
    formGml->addRow("Nom du fichier", m_lineEditGml);

    // Boutons Exporter / Annuler
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, central);
    m_buttonBox->button(QDialogButtonBox::Ok)->setText("Exporter");
    m_buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");

    // Tout est empilé verticalement
    auto *layoutPrincipal = new QVBoxLayout(central);
    layoutPrincipal->addWidget(groupLayer);
    layoutPrincipal->addWidget(groupDestination);
    layoutPrincipal->addWidget(m_groupShp);
    layoutPrincipal->addWidget(m_groupRaster);
    layoutPrincipal->addWidget(m_groupGml);
    layoutPrincipal->addWidget(m_buttonBox);

    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));

    // « Quand CECI arrive, appelle CELA »
    connect(m_comboLayer, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int) { onLayerChanged(); });
    connect(m_toolButtonBrowse, &QToolButton::clicked, this, &ExportWindow::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &ExportWindow::doExport);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
}

void ExportWindow::openForLayer(geoback::LayerId id)
{
    fillLayers(id);
    show();
    raise();
    activateWindow();
}

void ExportWindow::refreshLayers()
{
    fillLayers(currentLayerId());
}

// Remplit le menu déroulant avec les couches du backend et sélectionne `select` (ou la première)
void ExportWindow::fillLayers(geoback::LayerId select)
{
    m_comboLayer->blockSignals(true);
    m_comboLayer->clear();
    if (m_manager) {
        for (const geoback::LayerInfo &info : m_manager->listLayers()) {
            QString label = QString::fromStdString(info.name);
            // texte visible = label, donnée cachée = l'identifiant de la couche
            m_comboLayer->addItem(label, QVariant::fromValue<uint>(info.id));
        }
    }
    const int idx = m_comboLayer->findData(QVariant::fromValue<uint>(select));
    m_comboLayer->setCurrentIndex(idx >= 0 ? idx : (m_comboLayer->count() > 0 ? 0 : -1));
    m_comboLayer->blockSignals(false);
    onLayerChanged();
}

// Identifiant de la couche sélectionnée (InvalidLayerId s'il n'y en a pas)
geoback::LayerId ExportWindow::currentLayerId() const
{
    if (m_comboLayer->currentIndex() < 0) return geoback::InvalidLayerId;
    return static_cast<geoback::LayerId>(m_comboLayer->currentData().toUInt());
}

// Nouvelle couche choisie : noms de fichiers par défaut + formats possibles
void ExportWindow::onLayerChanged()
{
    const geoback::LayerId id = currentLayerId();
    const bool hasLayer = (id != geoback::InvalidLayerId && m_manager);
    m_buttonBox->button(QDialogButtonBox::Ok)->setEnabled(hasLayer);
    if (!hasLayer) {
        statusBar()->showMessage("Aucune couche : importe d'abord une couche.");
        return;
    }
    try {
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        // Nom de couche sans extension parasite
        const QString base = stripKnownExtension(QString::fromStdString(info.name)) + "_export";
        m_lineEditShp->setText(base + ".shp");
        m_lineEditRaster->setText(base + ".tif");
        m_lineEditGml->setText(base + ".gml");

        // Vecteur : Shapefile et GML.  Raster : GeoTIFF.
        const bool vector = (info.kind == geoback::LayerKind::Vector);

        // on coche donc GML d'office et pas Shapefile.
        const bool gmlSource = vector && isGmlPath(QString::fromStdString(info.source.location));

        m_groupShp->setEnabled(vector);              // le backend n'exporte que les vecteurs en .shp
        m_groupShp->setChecked(vector && !gmlSource);
        m_groupGml->setEnabled(vector);              // GML : vecteurs seulement
        m_groupGml->setChecked(gmlSource);           // coché d'office si la source est un GML
        m_groupRaster->setEnabled(!vector);          // GeoTIFF : rasters seulement
        m_groupRaster->setChecked(!vector);

        if (vector)
            statusBar()->showMessage(QString("%1 objet(s)").arg(info.featureCount));
        else
            statusBar()->showMessage("Couche raster");
    } catch (const std::exception &e) {
        statusBar()->showMessage(QString::fromUtf8(e.what()));
    }
}

// Bouton « Parcourir… » : choisir le dossier de sortie
void ExportWindow::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Dossier de sortie",
                                                          m_lineEditDirectory->text());
    if (!dir.isEmpty())
        m_lineEditDirectory->setText(dir);   // vide = l'utilisateur a annulé : on ne change rien
}

// Bouton « Exporter » : vérifications, puis export de chaque format coché, puis bilan
void ExportWindow::doExport()
{
    // Vérifications
    const geoback::LayerId id = currentLayerId();
    if (!m_manager || id == geoback::InvalidLayerId) {
        QMessageBox::warning(this, "Export", "Aucune couche sélectionnée.");
        return;
    }
    const QString dir = m_lineEditDirectory->text();
    if (!QDir(dir).exists()) {
        QMessageBox::warning(this, "Export", "Le dossier de sortie n'existe pas.");
        return;
    }
    if (!m_groupShp->isChecked() && !m_groupRaster->isChecked() && !m_groupGml->isChecked()) {
        QMessageBox::information(this, "Export", "Coche au moins un format d'export.");
        return;
    }

    QStringList ok, ko;   // réussites et échecs, affichés dans le message final

    //Shapefile
    if (m_groupShp->isEnabled() && m_groupShp->isChecked()) {
        // .shp exigé par le backend ; une autre extension (.gml...) est remplacée
        const QString name = withExtension(m_lineEditShp->text(), QStringList{ ".shp" });
        const QString p = QDir(dir).filePath(name);
        const QString stem = QFileInfo(p).absolutePath() + "/" + QFileInfo(p).completeBaseName();

        // Ne jamais écraser le fichier d'origine de la couche
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        const QFileInfo src(QString::fromStdString(info.source.location));
        // Un shapefile = plusieurs fichiers de même nom .shp .dbf : on compare sans extension,
        // mais seulement si la source est elle-même un shapefile.
        const bool sourceIsShp = (src.suffix().compare("shp", Qt::CaseInsensitive) == 0);
        const bool sameAsSource = sourceIsShp
                                      ? (src.absolutePath() + "/" + src.completeBaseName() == stem)
                                      : isSameFile(p, src.filePath());
        if (sameAsSource) {
            QMessageBox::warning(this, "Export", "Le fichier de sortie est le fichier d'origine "
                                                 "de la couche : choisis un autre nom.");
            return;
        }

        // Le backend refuse d'écraser : on demande, puis on supprime l'ancien shapefile
        if (QFile::exists(p)) {
            const auto answer = QMessageBox::question(this, "Export",
                                                      QString("« %1 » existe déjà. Le remplacer ?").arg(p));
            if (answer != QMessageBox::Yes) return;
            for (const char *ext : kShpParts) QFile::remove(stem + ext);
        }

        QString err;
        if (exportLayerShapefile(*m_manager, id, p, &err)) ok << p;
        else ko << p + " : " + err;
    }

    // Raster (GeoTIFF)
    if (m_groupRaster->isEnabled() && m_groupRaster->isChecked()) {
        const QString name = withExtension(m_lineEditRaster->text(), QStringList{ ".tif", ".tiff" });
        const QString p = QDir(dir).filePath(name);

        // Ne jamais écraser le fichier d'origine : à vérifier AVANT de supprimer quoi que ce soit
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        if (isSameFile(p, QString::fromStdString(info.source.location))) {
            ko << p + " : c'est le fichier d'origine de la couche, choisis un autre nom";
        } else if (!askReplace(this, p, { p })) {
            ko << p + " : annulé";
        } else {
            QString err;
            if (exportRaster(*m_manager, id, p, &err)) ok << p;
            else ko << p + " : " + err;
        }
    }

    // GML
    if (m_groupGml->isEnabled() && m_groupGml->isChecked()) {
        const QString name = withExtension(m_lineEditGml->text(), QStringList{ ".gml", ".xml" });
        const QString p = QDir(dir).filePath(name);

        // Ne jamais écraser le fichier d'origine (ni son .xsd) : à vérifier AVANT de supprimer
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        const QString sourcePath = QString::fromStdString(info.source.location);
        bool isSource = false;
        for (const QString &f : gmlFiles(p))
            isSource = isSource || isSameFile(f, sourcePath);

        if (isSource) {
            ko << p + " : c'est le fichier d'origine de la couche, choisis un autre nom";
        } else if (!askReplace(this, p, gmlFiles(p))) {
            ko << p + " : annulé";
        } else {
            QString err;
            if (exportGml(*m_manager, id, p, &err)) ok << p;
            else ko << p + " : " + err;
        }
    }


    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec :\n" + ko.join('\n');
    if (ko.isEmpty()) QMessageBox::information(this, "Export", msg);
    else              QMessageBox::warning(this, "Export", msg);
}
