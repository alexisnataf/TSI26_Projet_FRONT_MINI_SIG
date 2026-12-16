#pragma once

// Fenêtre « Importer un flux » : l'utilisateur colle l'URL d'un service WMS, WMTS ou WFS
// (adresse de base, avec « ? » ou URL GetCapabilities complète), se connecte, puis choisit
// une ou plusieurs couches dans la liste lue dans le GetCapabilities.

#include "fluxcapabilities.h"

#include <QDialog>
#include <QUrl>

#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;
class QTimer;
class QTreeWidget;

class FluxImportDialog : public QDialog
{
public:
    explicit FluxImportDialog(QWidget* parent = nullptr);

    // Résultat (après exec() == Accepted)
    flux::Type type() const { return m_type; }
    QUrl serviceUrl() const;              // URL de base du service (sans paramètres OGC)
    QUrl capabilitiesUrl() const;         // URL du GetCapabilities (WMTS : à passer au pilote GDAL)
    std::vector<flux::Layer> selectedLayers() const;

private:
    void connectToService();
    void onReply(QNetworkReply* reply);
    void fillList();
    void updateDetails();
    void setStatus(const QString& text, bool error = false);

    QComboBox*   m_typeBox;
    QComboBox*   m_urlBox;
    QPushButton* m_connectButton;
    QLabel*      m_status;
    QLineEdit*   m_search;
    QTreeWidget* m_list;
    QLabel*      m_details;
    QPushButton* m_importButton;

    QNetworkAccessManager* m_network;
    QNetworkReply*         m_reply = nullptr;
    QTimer*                m_timeout;

    flux::Type m_type = flux::Type::Wms;  // type du service connecté
    QUrl       m_url;                     // URL saisie, au moment de la connexion
    std::vector<flux::Layer> m_layers;
};
