#include "DllMacro.h"
#include "GlobalStorage.h"
#include "JobQueue.h"
#include "utils/PluginFactory.h"
#include "viewpages/ViewStep.h"

#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QPointer>
#include <QVBoxLayout>
#include <QWidget>

class DesktopViewStep final : public Calamares::ViewStep
{
    Q_OBJECT

public:
    using Calamares::ViewStep::ViewStep;

    ~DesktopViewStep() override
    {
        if (m_page && !m_page->parent())
            delete m_page.data();
    }

    QString prettyName() const override { return tr("Desktop and Login"); }

    QString prettyStatus() const override
    {
        return m_page
            ? tr("Desktop environment: %1<br/>Login manager: %2")
                  .arg(m_desktop->currentText().toHtmlEscaped(), m_login->currentText().toHtmlEscaped())
            : QString();
    }

    QWidget* widget() override
    {
        if (m_page)
            return m_page;

        m_page = new QWidget;
        auto* layout = new QVBoxLayout(m_page);
        auto* intro = new QLabel(tr("Choose the desktop environment and login manager to use after installation."));
        intro->setWordWrap(true);
        layout->addWidget(intro);

        m_desktop = new QComboBox;
        m_desktop->addItem(tr("KDE Plasma (default)"), "plasma");
        m_desktop->addItem(QStringLiteral("COSMIC"), "cosmic");
        m_desktop->addItem(QStringLiteral("GNOME"), "gnome");
        m_desktop->addItem(QStringLiteral("Hyprland"), "hyprland");
        m_desktop->addItem(QStringLiteral("XFCE"), "xfce");

        m_login = new QComboBox;
        m_login->addItem(tr("Plasma Login Manager"), "plasmalogin");
        m_login->addItem(QStringLiteral("SDDM"), "sddm");
        m_login->addItem(QStringLiteral("GDM"), "gdm");
        m_login->addItem(QStringLiteral("COSMIC Greeter"), "cosmic-greeter");

        connect(m_desktop, &QComboBox::currentIndexChanged, this, [this](int) {
            const QString desktop = m_desktop->currentData().toString();
            QString recommended;
            if (desktop == "plasma")
                recommended = "plasmalogin";
            else if (desktop == "cosmic")
                recommended = "cosmic-greeter";
            else if (desktop == "gnome")
                recommended = "gdm";
            else if (desktop == "xfce")
                recommended = "sddm";
            if (!recommended.isEmpty())
                m_login->setCurrentIndex(m_login->findData(recommended));
        });

        auto* form = new QFormLayout;
        form->addRow(tr("&Desktop environment"), m_desktop);
        form->addRow(tr("&Login manager"), m_login);
        layout->addLayout(form);
        layout->addStretch();
        return m_page;
    }

    bool isNextEnabled() const override { return true; }
    bool isBackEnabled() const override { return true; }
    bool isAtBeginning() const override { return true; }
    bool isAtEnd() const override { return true; }
    Calamares::JobList jobs() const override { return {}; }

    void onLeave() override
    {
        auto* storage = Calamares::JobQueue::instance()->globalStorage();
        storage->insert(QStringLiteral("persDesktop"), m_desktop->currentData().toString());
        storage->insert(QStringLiteral("persLogin"), m_login->currentData().toString());
    }

private:
    QPointer<QWidget> m_page;
    QComboBox* m_desktop = nullptr;
    QComboBox* m_login = nullptr;
};

CALAMARES_PLUGIN_FACTORY_DECLARATION(PersDesktopFactory)
CALAMARES_PLUGIN_FACTORY_DEFINITION(PersDesktopFactory, registerPlugin<DesktopViewStep>();)

#include "DesktopViewStep.moc"
