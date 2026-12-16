#include "geojsonextrusiondialog.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QStringList>
#include <QVBoxLayout>

#include <gdal.h>
#include <ogr_api.h>
#include <ogr_core.h>

namespace geojsonextrusion {

namespace {

struct FileContent {
    bool polygons = false;     // au moins une couche polygonale (ou de type mixte)
    bool hasZ = false;         // géométries en [x, y, z]
    QStringList numericFields;
    QStringList otherFields;
};

// Lit l'en-tête du fichier avec GDAL : types de géométrie et champs
bool inspect(const QString& path, FileContent* c)
{
    GDALAllRegister();
    GDALDatasetH ds = GDALOpenEx(path.toUtf8().constData(), GDAL_OF_VECTOR | GDAL_OF_READONLY,
                                 nullptr, nullptr, nullptr);
    if (!ds) return false;

    for (int i = 0; i < GDALDatasetGetLayerCount(ds); ++i) {
        OGRLayerH layer = GDALDatasetGetLayer(ds, i);
        const OGRwkbGeometryType type = OGR_L_GetGeomType(layer);
        const OGRwkbGeometryType flat = wkbFlatten(type);
        if (flat == wkbPolygon || flat == wkbMultiPolygon || flat == wkbUnknown ||
            flat == wkbGeometryCollection) {
            c->polygons = true;
        }
        if (wkbHasZ(type)) c->hasZ = true;

        OGRFeatureDefnH defn = OGR_L_GetLayerDefn(layer);
        for (int f = 0; f < OGR_FD_GetFieldCount(defn); ++f) {
            OGRFieldDefnH field = OGR_FD_GetFieldDefn(defn, f);
            const QString name = QString::fromUtf8(OGR_Fld_GetNameRef(field));
            const OGRFieldType ft = OGR_Fld_GetType(field);
            QStringList& list = (ft == OFTInteger || ft == OFTInteger64 || ft == OFTReal)
                                    ? c->numericFields : c->otherFields;
            if (!list.contains(name)) list << name;
        }
    }
    GDALClose(ds);
    return true;
}

}  // namespace

Result ask(QWidget* parent, const QString& path, MapWidget::Extrusion* out)
{
    FileContent content;
    if (!inspect(path, &content) || !content.polygons) return Result::NotApplicable;

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Import GeoJSON — information 2.5D"));
    dlg.setMinimumWidth(440);
    auto* layout = new QVBoxLayout(&dlg);

    auto* question = new QLabel(
        QObject::tr("<b>« %1 » comporte-t-il une information de hauteur (2.5D) ?</b>")
            .arg(QFileInfo(path).fileName().toHtmlEscaped()), &dlg);
    question->setWordWrap(true);
    layout->addWidget(question);

    auto* rNone  = new QRadioButton(QObject::tr("Non : couche à plat (2D)"), &dlg);
    auto* rZ     = new QRadioButton(QObject::tr("Oui : altitude dans les coordonnées (Z)"), &dlg);
    auto* rField = new QRadioButton(QObject::tr("Oui : hauteur donnée par un champ"), &dlg);
    auto* group = new QButtonGroup(&dlg);
    for (QRadioButton* r : {rNone, rZ, rField}) group->addButton(r);

    if (!content.hasZ) {
        rZ->setEnabled(false);
        rZ->setText(rZ->text() + QObject::tr(" — aucun Z dans ce fichier"));
    }

    // Champs : numériques d'abord, puis les autres (un texte « 12.5 » reste lisible)
    auto* fields = new QComboBox(&dlg);
    fields->addItems(content.numericFields);
    if (!content.numericFields.isEmpty() && !content.otherFields.isEmpty())
        fields->insertSeparator(fields->count());
    fields->addItems(content.otherFields);
    if (fields->count() == 0) {
        rField->setEnabled(false);
        rField->setText(rField->text() + QObject::tr(" — aucun champ dans ce fichier"));
    }

    auto* fieldRow = new QHBoxLayout;
    fieldRow->setContentsMargins(24, 0, 0, 0);      // sous l'option « champ »
    fieldRow->addWidget(new QLabel(QObject::tr("Champ de hauteur :"), &dlg));
    fieldRow->addWidget(fields, 1);

    layout->addWidget(rNone);
    layout->addWidget(rZ);
    layout->addWidget(rField);
    layout->addLayout(fieldRow);

    auto* hint = new QLabel(QObject::tr(
        "La valeur du champ est l'altitude du haut du volume, en mètres. Un champ « base » "
        "ou « min_height », s'il existe, donne le bas du volume (sinon le sol).\n"
        "Les volumes s'affichent en vue 3D."), &dlg);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: palette(mid);"));
    layout->addSpacing(6);
    layout->addWidget(hint);

    // Choix proposé : un champ nommé « hauteur » / « height », sinon le Z, sinon 2D
    int heightIndex = -1;
    for (int i = 0; i < fields->count(); ++i) {
        const QString f = fields->itemText(i).toLower();
        if (f == QLatin1String("hauteur") || f == QLatin1String("height")) { heightIndex = i; break; }
    }
    if (heightIndex >= 0) {
        rField->setChecked(true);
        fields->setCurrentIndex(heightIndex);
    } else if (content.hasZ) {
        rZ->setChecked(true);
    } else {
        rNone->setChecked(true);
    }
    fields->setEnabled(rField->isChecked());
    QObject::connect(rField, &QRadioButton::toggled, fields, &QWidget::setEnabled);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("Importer"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QObject::tr("Annuler"));
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted) return Result::Cancelled;

    out->field.clear();
    if (rField->isChecked()) {
        out->mode = MapWidget::Extrusion::Field;
        out->field = fields->currentText();
    } else if (rZ->isChecked()) {
        out->mode = MapWidget::Extrusion::Z;
    } else {
        out->mode = MapWidget::Extrusion::None;
    }
    return Result::Chosen;
}

}  // namespace geojsonextrusion
