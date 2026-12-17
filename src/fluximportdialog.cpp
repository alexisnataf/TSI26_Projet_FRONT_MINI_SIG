#include "fluximportdialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kTimeoutMs = 30000;
constexpr int kIndexRole = Qt::UserRole;      // index de la couche dans m_layers

// Choix du type : la détection automatique d'abord
enum TypeChoice { Auto = 0, Wms, Wmts, Wfs };

}  // namespace

FluxImportDialog::FluxImportDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Importer un flux"));
    resize(720, 520);

    m_typeBox = new QComboBox(this);
    m_typeBox->addItems({tr("Détection automatique"), "WMS", "WMTS", "WFS"});

    // URL : saisie libre, avec les services de la Géoplateforme (IGN) en exemple
    m_urlBox = new QComboBox(this);
    m_urlBox->setEditable(true);
    m_urlBox->setInsertPolicy(QComboBox::NoInsert);
    m_urlBox->addItems({"https://data.geopf.fr/wms-r/wms?", "https://data.geopf.fr/wms-v/wms?",
                        "https://data.geopf.fr/wmts?", "https://data.geopf.fr/wfs/ows?"});
    m_urlBox->setCurrentText(QString());
    m_urlBox->lineEdit()->setPlaceholderText(
        tr("URL du service ou du GetCapabilities, ex. https://data.geopf.fr/wms-r/wms?"));
    m_urlBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_connectButton = new QPushButton(tr("Se connecter"), this);
    m_connectButton->setDefault(true);           // Entrée dans l'URL = se connecter
    auto* urlRow = new QHBoxLayout;
    urlRow->addWidget(m_urlBox, 1);
    urlRow->addWidget(m_connectButton);

    auto* form = new QFormLayout;
    form->addRow(tr("Type de flux :"), m_typeBox);
    form->addRow(tr("URL :"), urlRow);

    m_status = new QLabel(tr("Saisissez l'URL d'un service puis « Se connecter »."), this);
    m_status->setWordWrap(true);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Rechercher une couche (titre ou nom)"));
    m_search->setClearButtonEnabled(true);
    m_search->setEnabled(false);

    m_list = new QTreeWidget(this);
    m_list->setColumnCount(2);
    m_list->setHeaderLabels({tr("Titre"), tr("Nom")});
    m_list->setRootIsDecorated(false);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setSortingEnabled(true);
    m_list->sortByColumn(0, Qt::AscendingOrder);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::Interactive);
    m_list->header()->resizeSection(1, 260);

    m_details = new QLabel(this);
    m_details->setWordWrap(true);
    m_details->setTextFormat(Qt::RichText);
    m_details->setMinimumHeight(60);
    m_details->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_importButton = buttons->button(QDialogButtonBox::Ok);
    m_importButton->setText(tr("Importer"));
    m_importButton->setEnabled(false);
    m_importButton->setAutoDefault(false);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Annuler"));

    auto* hint = new QLabel(tr("Les données sont téléchargées sur la partie visible de la carte. "
                               "Les couches WMS / WMTS se rechargent quand on déplace ou zoome la carte."),
                            this);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: palette(mid);"));

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_status);
    layout->addWidget(m_search);
    layout->addWidget(m_list, 1);
    layout->addWidget(m_details);
    layout->addWidget(hint);
    layout->addWidget(buttons);

    m_network = new QNetworkAccessManager(this);
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        if (m_reply) m_reply->abort();          // -> onReply avec OperationCanceledError
    });

    connect(m_connectButton, &QPushButton::clicked, this, &FluxImportDialog::connectToService);
    connect(m_search, &QLineEdit::textChanged, this, &FluxImportDialog::fillList);
    connect(m_urlBox, &QComboBox::editTextChanged, this, [this] {
        m_importButton->setDefault(false);       // nouvelle URL : Entrée = se connecter
        m_connectButton->setDefault(true);
    });
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &FluxImportDialog::updateDetails);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QUrl FluxImportDialog::serviceUrl() const
{
    return flux::baseUrl(m_url);
}

QUrl FluxImportDialog::capabilitiesUrl() const
{
    return flux::capabilitiesUrl(m_url, m_type);
}

std::vector<flux::Layer> FluxImportDialog::selectedLayers() const
{
    std::vector<flux::Layer> out;
    for (QTreeWidgetItem* item : m_list->selectedItems()) {
        const int i = item->data(0, kIndexRole).toInt();
        if (i >= 0 && i < static_cast<int>(m_layers.size())) out.push_back(m_layers[i]);
    }
    return out;
}

void FluxImportDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color: #b00020;") : QString());
}

void FluxImportDialog::connectToService()
{
    const QString text = m_urlBox->currentText().trimmed();
    QUrl url = QUrl::fromUserInput(text);
    if (text.isEmpty() || !url.isValid() || url.host().isEmpty()) {
        setStatus(tr("URL invalide."), true);
        return;
    }

    flux::Type type = flux::Type::Wms;
    switch (m_typeBox->currentIndex()) {
    case Wms:  type = flux::Type::Wms;  break;
    case Wmts: type = flux::Type::Wmts; break;
    case Wfs:  type = flux::Type::Wfs;  break;
    default:
        if (!flux::detectType(url, &type)) {
            setStatus(tr("Type de service non reconnu dans l'URL : choisissez WMS, WMTS ou WFS."), true);
            return;
        }
        break;
    }

    if (m_reply) {                                    // connexion précédente abandonnée
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    m_type = type;
    m_url = url;
    m_layers.clear();
    m_list->clear();
    m_search->setEnabled(false);
    m_importButton->setEnabled(false);
    m_details->clear();

    const QUrl capabilities = flux::capabilitiesUrl(url, type);
    setStatus(tr("Connexion au service %1…").arg(flux::typeName(type)));
    m_connectButton->setEnabled(false);

    QNetworkRequest request(capabilities);
    request.setRawHeader("User-Agent", "TSI26-MiniSIG/1.0 (Qt)");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_network->get(request);
    QNetworkReply* reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onReply(reply); });
    m_timeout->start(kTimeoutMs);
}

void FluxImportDialog::onReply(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != m_reply) return;
    m_reply = nullptr;
    m_timeout->stop();
    m_connectButton->setEnabled(true);

    const QByteArray body = reply->readAll();
    QString error;
    m_layers = flux::parseCapabilities(body, m_type, &error);

    if (m_layers.empty()) {
        // Erreur du serveur (dans le XML) plus parlante que l'erreur réseau, si elle existe
        if (reply->error() == QNetworkReply::OperationCanceledError)
            error = tr("Le serveur n'a pas répondu dans les %1 s.").arg(kTimeoutMs / 1000);
        else if (reply->error() != QNetworkReply::NoError && body.isEmpty())
            error = reply->errorString();
        setStatus(tr("Échec du GetCapabilities : %1").arg(error), true);
        return;
    }

    setStatus(tr("%1 couche(s) %2 disponible(s). Sélectionnez-en une ou plusieurs (Ctrl / Maj).")
                  .arg(m_layers.size()).arg(flux::typeName(m_type)));
    m_search->setEnabled(true);
    m_connectButton->setDefault(false);          // Entrée = importer la sélection
    m_importButton->setDefault(true);
    fillList();
    m_search->setFocus();
}

void FluxImportDialog::fillList()
{
    const QString filter = m_search->text().trimmed();
    m_list->setSortingEnabled(false);
    m_list->clear();
    for (int i = 0; i < static_cast<int>(m_layers.size()); ++i) {
        const flux::Layer& l = m_layers[i];
        const QString title = l.title.isEmpty() ? l.name : l.title;
        if (!filter.isEmpty() && !title.contains(filter, Qt::CaseInsensitive) &&
            !l.name.contains(filter, Qt::CaseInsensitive))
            continue;
        auto* item = new QTreeWidgetItem(m_list, {title, l.name});
        item->setData(0, kIndexRole, i);
        item->setToolTip(0, title);
        item->setToolTip(1, l.name);
        // WMS : la carte demande les images en EPSG:2154
        if (m_type == flux::Type::Wms && !l.crs.isEmpty() && !l.supportsCrs(QStringLiteral("EPSG:2154"))) {
            for (int c = 0; c < 2; ++c) {
                item->setForeground(c, palette().brush(QPalette::Disabled, QPalette::Text));
                item->setToolTip(c, tr("Cette couche n'annonce pas EPSG:2154 (Lambert-93)"));
            }
        }
    }
    m_list->setSortingEnabled(true);
    updateDetails();
}

void FluxImportDialog::updateDetails()
{
    const std::vector<flux::Layer> selected = selectedLayers();
    m_importButton->setEnabled(!selected.empty());
    if (selected.size() != 1) {
        m_details->setText(selected.empty() ? QString()
                                            : tr("%1 couches sélectionnées.").arg(selected.size()));
        return;
    }
    const flux::Layer& l = selected.front();
    QString html = QStringLiteral("<b>%1</b> — <code>%2</code>")
                       .arg((l.title.isEmpty() ? l.name : l.title).toHtmlEscaped(), l.name.toHtmlEscaped());
    if (!l.abstract.isEmpty()) {
        QString a = l.abstract.simplified();
        if (a.size() > 400) a = a.left(400) + QStringLiteral("…");
        html += QStringLiteral("<br>") + a.toHtmlEscaped();
    }
    if (m_type == flux::Type::Wms && !l.crs.isEmpty() && !l.supportsCrs(QStringLiteral("EPSG:2154")))
        html += QStringLiteral("<br><span style='color:#b00020'>%1</span>")
                    .arg(tr("Attention : la couche n'annonce pas EPSG:2154, l'image risque d'être refusée."));
    m_details->setText(html);
}
