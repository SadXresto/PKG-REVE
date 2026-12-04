#include "app/Application.h"

#include "core/FormatUtil.h"
#include "core/IFormatParser.h"
#include "core/Logging.h"
#include "core/ProcessInfo.h"
#include "data/ThemeManager.h"
#include "ui/AboutDialog.h"
#include "ui/AiChatPanel.h"
#include "ui/DialogCapture.h"
#include "ui/FileEditor.h"
#include "ui/HelpDialog.h"
#include "ui/MainWindow.h"
#include "ui/OnboardingDialog.h"

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHoverEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPixmap>
#include <QStyle>
#include <QStyleFactory>
#include <QThread>
#include <QTextStream>
#include <QThreadPool>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

namespace pkg {
namespace {

constexpr auto kLogCategory = "app";

int effectiveWorkerCount(int configured)
{
    if (configured > 0)
        return std::clamp(configured, 1, 64);
    const int cores = QThread::idealThreadCount();
    // Low-end machines often report 2-4 threads; never exceed 4 by default so
    // that the UI thread keeps its share of the CPU.
    return std::clamp(cores, 1, 4);
}

/// A screenshot run under the offscreen platform never receives a real pointer
/// or keyboard, so nothing would ever be hovered or focused on its own. The
/// activity rail is the visible control that styles all three states, so the
/// capture drives it explicitly instead of guessing at delays.
bool applyScreenshotState(QWidget* window, const QString& state, QString* error)
{
    if (state.isEmpty())
        return true;

    auto* rail = window->findChild<QWidget*>(QStringLiteral("activityBar"));
    QToolButton* target = nullptr;
    if (rail != nullptr) {
        const QList<QToolButton*> buttons = rail->findChildren<QToolButton*>(
            QStringLiteral("activityButton"), Qt::FindDirectChildrenOnly);
        for (QToolButton* button : buttons) {
            // The checked item already carries its own accent rail; an unchecked
            // one shows the state under test without mixing the two.
            if (!button->isChecked()) {
                target = button;
                break;
            }
        }
        if (target == nullptr && !buttons.isEmpty())
            target = buttons.first();
    }
    if (target == nullptr) {
        *error = QStringLiteral("the activity rail has no button to put into the %1 state")
                     .arg(state);
        return false;
    }

    window->activateWindow();

    if (state == QLatin1String("hover") || state == QLatin1String("pressed")) {
        target->setAttribute(Qt::WA_UnderMouse, true);
        QEvent enter(QEvent::Enter);
        QApplication::sendEvent(target, &enter);
        const QPointF centre(target->width() / 2.0, target->height() / 2.0);
        QHoverEvent hover(QEvent::HoverEnter, centre, centre, centre);
        QApplication::sendEvent(target, &hover);
    }

    if (state == QLatin1String("pressed")) {
        const QPointF centre(target->width() / 2.0, target->height() / 2.0);
        QMouseEvent press(QEvent::MouseButtonPress, centre,
                          target->mapToGlobal(centre.toPoint()), Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &press);
    } else if (state == QLatin1String("focus")) {
        target->setFocus(Qt::TabFocusReason);
    } else if (state != QLatin1String("hover")) {
        *error = QStringLiteral("unknown screenshot state '%1' (expected hover, focus or "
                                "pressed)")
                     .arg(state);
        return false;
    }

    target->update();
    QApplication::processEvents();
    return true;
}

}  // namespace

Application::Application(QApplication& app, QObject* parent)
    : QObject(parent), m_app(app)
{
}

Application::~Application()
{
    m_database.close();
}

bool Application::initialize(const StartupOptions& options)
{
    if (m_initialized)
        return true;

    // A predictable, flat look; also avoids style-driven animation work on
    // low-end hardware.
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        m_app.setStyle(fusion);

    const QString dataDirectory = Settings::dataDirectory();
    if (!QDir().mkpath(dataDirectory)) {
        m_startupError = QStringLiteral("Cannot create the PKG Studio data directory: %1")
                             .arg(dataDirectory);
        return false;
    }

    Logger::instance().initialize(Settings::logsDirectory(), LogLevel::Info);
    Logger::installCrashHandler(Settings::logsDirectory(),
                                QApplication::applicationVersion());
    logInfo(QString::fromLatin1(kLogCategory),
            QStringLiteral("Starting PKG Studio %1").arg(QApplication::applicationVersion()));
    logInfo(QString::fromLatin1(kLogCategory),
            QStringLiteral("Data directory: %1").arg(dataDirectory));

    const Status opened = m_database.open(Settings::databasePath());
    if (!opened) {
        m_startupError = QStringLiteral("Cannot open the local database: %1")
                             .arg(opened.error().detail.isEmpty() ? opened.error().message
                                                                  : opened.error().detail);
        logError(QString::fromLatin1(kLogCategory), m_startupError);
        return false;
    }

    Settings::instance().attach(&m_database);
    ParserRegistry::registerBuiltins();
    logInfo(QString::fromLatin1(kLogCategory),
            QStringLiteral("Registered parsers: %1")
                .arg(ParserRegistry::instance().parserIds().join(QStringLiteral(", "))));

    AppSettings settings = Settings::instance().values();
    Logger::instance().setMinLevel(settings.logLevel);
    Logger::instance().setFileLoggingEnabled(settings.fileLogging);

    ThemeManager::instance().initialize(Settings::themesDirectory());
    if (!options.themeId.isEmpty() && ThemeManager::instance().contains(options.themeId))
        settings.themeId = options.themeId;
    if (!ThemeManager::instance().setCurrent(settings.themeId)) {
        logWarning(QString::fromLatin1(kLogCategory),
                   QStringLiteral("Configured theme '%1' is unavailable; using default")
                       .arg(settings.themeId));
        settings.themeId = ThemeManager::instance().current().id;
    }
    ThemeManager::apply(ThemeManager::instance().current(), m_app);

    QFont appFont = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    if (!settings.fontFamily.isEmpty())
        appFont.setFamily(settings.fontFamily);
    m_app.setFont(appFont);

    if (settings.lightweight) {
        QApplication::setEffectEnabled(Qt::UI_AnimateMenu, false);
        QApplication::setEffectEnabled(Qt::UI_AnimateCombo, false);
        QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, false);
        QApplication::setEffectEnabled(Qt::UI_FadeMenu, false);
        QApplication::setEffectEnabled(Qt::UI_FadeTooltip, false);
    }

    QThreadPool::globalInstance()->setMaxThreadCount(effectiveWorkerCount(settings.workerThreads));
    logInfo(QString::fromLatin1(kLogCategory),
            QStringLiteral("Worker threads: %1, logical cores: %2")
                .arg(QThreadPool::globalInstance()->maxThreadCount())
                .arg(QThread::idealThreadCount()));

    m_window = new ui::MainWindow(m_database);
    m_initialized = true;
    return true;
}

int Application::run(const StartupOptions& options)
{
    if (m_window == nullptr) {
        QTextStream(stderr) << QStringLiteral("PKG Studio failed to start: %1\n")
                                   .arg(m_startupError);
        return 1;
    }

    m_window->resize(1440, 900);
    m_window->show();

    if (!options.projectPath.isEmpty())
        m_window->openProject(options.projectPath);
    for (const QString& file : options.files) {
        if (!m_window->openFile(file))
            logWarning(QString::fromLatin1(kLogCategory),
                       QStringLiteral("Could not open %1").arg(file));
    }
    const bool hasStartupContent = !options.files.isEmpty() || !options.projectPath.isEmpty();
    if (!hasStartupContent) {
        // Only a plain launch restores the previous workspace. Explicit files or
        // a project on the command line must not drag old tabs back in, which
        // would confuse a demo or a screenshot run.
        m_window->restoreSession();
    }
    // The guided tour is for a real first launch only: never a screenshot or
    // self-test run, which must not block on a modal dialog.
    if (!hasStartupContent && options.screenshotPath.isEmpty() && !options.selfTest
        && m_database.setting(QStringLiteral("ui.onboarded")) != QLatin1String("true")) {
        m_window->showOnboarding();
    }

    if (!options.screenshotDialog.isEmpty()) {
        if (options.screenshotPath.isEmpty()) {
            QTextStream(stderr)
                << QStringLiteral("--screenshot-dialog requires --screenshot <path>\n");
            return 2;
        }
        std::unique_ptr<QMessageBox> aboutDialog;
        std::unique_ptr<QDialog> helpDialog;
        std::unique_ptr<QDialog> aiDialog;
        QWidget* dialog = nullptr;
        if (options.screenshotDialog == QLatin1String("about")) {
            aboutDialog.reset(ui::createAboutDialog(m_window, m_window->samplesPath()));
            dialog = aboutDialog.get();
        } else if (options.screenshotDialog == QLatin1String("feature-status")
                   || options.screenshotDialog == QLatin1String("featureStatus")) {
            helpDialog.reset(
                ui::HelpDialog::createTopicDialog(m_window, QStringLiteral("help.featureStatus")));
            dialog = helpDialog.get();
        } else if (options.screenshotDialog == QLatin1String("onboarding")) {
            aiDialog = std::make_unique<ui::OnboardingDialog>(
                QApplication::applicationVersion(), m_window);
            aiDialog->setObjectName(QStringLiteral("onboardingDialog"));
            dialog = aiDialog.get();
        } else if (options.screenshotDialog == QLatin1String("ai")) {
            // The chat is a dock in the main window; wrap it for a standalone
            // capture so the dialog screenshot mode still documents it.
            aiDialog = std::make_unique<QDialog>(m_window);
            aiDialog->setWindowTitle(QStringLiteral("PKG Studio AI chat"));
            aiDialog->resize(460, 700);
            auto* aiLayout = new QVBoxLayout(aiDialog.get());
            aiLayout->setContentsMargins(0, 0, 0, 0);
            aiLayout->addWidget(new ui::AiChatPanel(
                m_database, [this]() { return m_window->activeEditor(); }, aiDialog.get()));
            dialog = aiDialog.get();
        } else {
            QTextStream(stderr)
                << QStringLiteral("Unknown --screenshot-dialog '%1' (expected about, "
                                  "feature-status or ai)\n")
                       .arg(options.screenshotDialog);
            return 2;
        }
        if (dialog == nullptr) {
            QTextStream(stderr) << QStringLiteral("Could not build the '%1' dialog\n")
                                       .arg(options.screenshotDialog);
            return 2;
        }
        QString error;
        const bool saved = ui::captureDialog(dialog, options.screenshotPath, &error);
        if (saved) {
            QTextStream(stdout) << QStringLiteral("dialog screenshot: %1 -> %2\n")
                                       .arg(options.screenshotDialog, options.screenshotPath);
            logInfo(QString::fromLatin1(kLogCategory),
                    QStringLiteral("Captured the %1 dialog to %2")
                        .arg(options.screenshotDialog, options.screenshotPath));
        } else {
            QTextStream(stderr) << QStringLiteral("dialog screenshot failed: %1\n").arg(error);
            logError(QString::fromLatin1(kLogCategory),
                     QStringLiteral("Dialog screenshot failed: %1").arg(error));
        }
        return saved ? 0 : 2;
    }

    if (!options.screenshotPath.isEmpty()) {
        if (!options.screenshotState.isEmpty() && options.screenshotState != QLatin1String("hover")
            && options.screenshotState != QLatin1String("focus")
            && options.screenshotState != QLatin1String("pressed")) {
            QTextStream(stderr) << QStringLiteral("Unknown --screenshot-state '%1' (expected "
                                                  "hover, focus or pressed)\n")
                                       .arg(options.screenshotState);
            return 2;
        }
        if (options.screenshotTab == QLatin1String("analysis"))
            m_window->showAnalysisTabForCurrentEditor();
        else if (options.screenshotTab == QLatin1String("inspector"))
            m_window->showByteInspectorForCurrentEditor();
        else if (options.screenshotTab == QLatin1String("structure"))
            m_window->showStructureForCurrentEditor();
        else if (options.screenshotTab == QLatin1String("code"))
            m_window->showCodeTabForCurrentEditor();
        else if (options.screenshotTab == QLatin1String("chat"))
            m_window->showAiAssistant();
        else if (options.screenshotTab == QLatin1String("navigator")) {
            m_window->showProjectNavigator();
            m_window->setSidebarWidth(640);
        } else if (options.screenshotTab == QLatin1String("tests")) {
            m_window->showTestCenter();
            m_window->setSidebarWidth(640);
        } else if (options.screenshotTab == QLatin1String("plugins")) {
            m_window->showPluginStudio();
            m_window->setSidebarWidth(640);
        }
        else if (options.screenshotTab == QLatin1String("devflow")) {
            const QString tab = options.screenshotDevFlowTab.isEmpty()
                                    ? QStringLiteral("dashboard")
                                    : options.screenshotDevFlowTab;
            if (m_window->showDevFlowWorkspace(tab).isEmpty()) {
                QTextStream(stderr)
                    << QStringLiteral("Unknown --screenshot-devflow-tab '%1' (expected "
                                      "dashboard, build, errors, tasks, snapshots, health or "
                                      "workflows)\n")
                           .arg(tab);
                return 2;
            }
            m_window->setSidebarWidth(640);
        } else if (!options.screenshotTab.isEmpty() &&
                   options.screenshotTab != QLatin1String("hex") &&
                   options.screenshotTab != QLatin1String("gameforge"))
            logWarning(QString::fromLatin1(kLogCategory),
                       QStringLiteral("Unknown --screenshot-tab '%1'")
                           .arg(options.screenshotTab));
        if (options.screenshotWidth > 0 && options.screenshotHeight > 0)
            m_window->resize(options.screenshotWidth, options.screenshotHeight);
        QString stateError;
        if (!applyScreenshotState(m_window, options.screenshotState, &stateError)) {
            QTextStream(stderr) << QStringLiteral("screenshot failed: %1\n").arg(stateError);
            logError(QString::fromLatin1(kLogCategory), stateError);
            return 2;
        }
        const QString path = options.screenshotPath;

        // The GameForge workspace scans and analyzes on worker threads, so the
        // capture waits for the real result instead of guessing a delay. The
        // sidebar is widened for the capture only: the graph is unreadable at
        // its 290 px default.
        if (options.screenshotTab == QLatin1String("gameforge")) {
            const QString tab = options.screenshotGameForgeTab.isEmpty()
                                    ? QStringLiteral("graph")
                                    : options.screenshotGameForgeTab;
            if (m_window->showGameForgeWorkspace(tab).isEmpty()) {
                QTextStream(stderr)
                    << QStringLiteral("Unknown --screenshot-gameforge-tab '%1' (expected "
                                      "inventory, graph, config, portability or intel)\n")
                           .arg(tab);
                return 2;
            }
            m_window->setSidebarWidth(760);
            auto* poll = new QTimer(this);
            auto waited = std::make_shared<int>(0);
            poll->setInterval(200);
            connect(poll, &QTimer::timeout, this, [this, poll, waited, path]() {
                *waited += poll->interval();
                if (m_window->gameForgeAnalysisReady() && *waited >= 800) {
                    poll->stop();
                    QTimer::singleShot(250, this, [this, path]() {
                        const QPixmap shot = m_window->grab();
                        const bool saved = shot.save(path);
                        if (saved) {
                            logInfo(QString::fromLatin1(kLogCategory),
                                    QStringLiteral("Screenshot saved: %1").arg(path));
                            QTextStream(stdout) << QStringLiteral("screenshot: %1 (%2x%3)\n")
                                                       .arg(path)
                                                       .arg(shot.width())
                                                       .arg(shot.height());
                        } else {
                            logError(QString::fromLatin1(kLogCategory),
                                     QStringLiteral("Cannot save screenshot: %1").arg(path));
                        }
                        QCoreApplication::exit(saved ? 0 : 2);
                    });
                } else if (*waited >= 30000) {
                    poll->stop();
                    QTextStream(stderr)
                        << QStringLiteral("GameForge analysis did not finish within 30 s\n");
                    QCoreApplication::exit(2);
                }
            });
            poll->start();
            return m_app.exec();
        }
        // The Navigator and Test Center scan/detect on worker threads, so wait
        // for the real result instead of guessing a delay.
        if (options.screenshotTab == QLatin1String("navigator")
            || options.screenshotTab == QLatin1String("tests")) {
            const bool navigator = options.screenshotTab == QLatin1String("navigator");
            const QString tabName = options.screenshotTab;
            auto* poll = new QTimer(this);
            auto waited = std::make_shared<int>(0);
            poll->setInterval(200);
            connect(poll, &QTimer::timeout, this,
                    [this, poll, waited, path, navigator, tabName]() {
                *waited += poll->interval();
                const bool ready = navigator ? m_window->projectNavigatorReady()
                                             : m_window->testCenterReady();
                if (ready && *waited >= 700) {
                    poll->stop();
                    QTimer::singleShot(250, this, [this, path]() {
                        const QPixmap shot = m_window->grab();
                        const bool saved = shot.save(path);
                        if (saved) {
                            logInfo(QString::fromLatin1(kLogCategory),
                                    QStringLiteral("Screenshot saved: %1").arg(path));
                            QTextStream(stdout) << QStringLiteral("screenshot: %1 (%2x%3)\n")
                                                       .arg(path)
                                                       .arg(shot.width())
                                                       .arg(shot.height());
                        } else {
                            logError(QString::fromLatin1(kLogCategory),
                                     QStringLiteral("Cannot save screenshot: %1").arg(path));
                        }
                        QCoreApplication::exit(saved ? 0 : 2);
                    });
                } else if (*waited >= 30000) {
                    poll->stop();
                    QTextStream(stderr) << QStringLiteral("The %1 workspace did not finish "
                                                          "scanning within 30 s\n")
                                               .arg(tabName);
                    QCoreApplication::exit(2);
                }
            });
            poll->start();
            return m_app.exec();
        }

        QTimer::singleShot(1500, this, [this, path]() {
            const QPixmap shot = m_window->grab();
            const bool saved = shot.save(path);
            if (saved) {
                logInfo(QString::fromLatin1(kLogCategory),
                        QStringLiteral("Screenshot saved: %1").arg(path));
                QTextStream(stdout) << QStringLiteral("screenshot: %1 (%2x%3)\n")
                                           .arg(path)
                                           .arg(shot.width())
                                           .arg(shot.height());
            } else {
                logError(QString::fromLatin1(kLogCategory),
                         QStringLiteral("Cannot save screenshot: %1").arg(path));
            }
            QCoreApplication::exit(saved ? 0 : 2);
        });
        return m_app.exec();
    }

    if (options.selfTest) {
        scheduleSelfTest();
        return m_app.exec();
    }

    return m_app.exec();
}

void Application::scheduleSelfTest()
{
    auto* timer = new QTimer(this);
    timer->setInterval(150);
    auto attempts = std::make_shared<int>(0);
    auto* window = m_window;

    connect(timer, &QTimer::timeout, this, [this, timer, attempts, window]() {
        ++(*attempts);
        const bool filesOpen = window->openFileCount() > 0;
        const bool analyzed = window->allEditorsAnalyzed();
        const bool noPending = window->activeAnalysisCount() == 0;

        if (filesOpen && analyzed && noPending) {
            timer->stop();
            printSelfTestReport(true, QStringLiteral("analysis completed"));
            QCoreApplication::exit(0);
            return;
        }
        if (*attempts >= 80) {  // ~12 seconds
            timer->stop();
            const QString reason =
                QStringLiteral("timed out (files open: %1, analyzed: %2, pending: %3)")
                    .arg(filesOpen)
                    .arg(analyzed)
                    .arg(window->activeAnalysisCount());
            printSelfTestReport(false, reason);
            QCoreApplication::exit(1);
        }
    });
    timer->start();
}

void Application::printSelfTestReport(bool passed, const QString& reason) const
{
    QTextStream out(stdout);
    out << QStringLiteral("PKG Studio self-test\n");
    out << QStringLiteral("  result: %1 (%2)\n")
               .arg(passed ? QStringLiteral("PASS") : QStringLiteral("FAIL"), reason);
    out << QStringLiteral("  version: %1\n").arg(QApplication::applicationVersion());
    out << QStringLiteral("  platform: %1\n").arg(m_app.platformName());
    out << QStringLiteral("  theme: %1\n").arg(ThemeManager::instance().current().id);
    out << QStringLiteral("  database schema: %1\n").arg(m_database.schemaVersion());
    out << QStringLiteral("  parsers: %1\n")
               .arg(ParserRegistry::instance().parserIds().join(QStringLiteral(", ")));
    out << QStringLiteral("  project: %1\n")
               .arg(m_window ? m_window->projectPath() : QString());
    out << QStringLiteral("  open files: %1\n").arg(m_window ? m_window->openFileCount() : 0);
    if (m_window != nullptr) {
        for (const QString& path : m_window->openPaths())
            out << QStringLiteral("    - %1\n").arg(path);
    }
    const auto resident = sysinfo::currentResidentBytes();
    out << QStringLiteral("  resident memory: %1\n")
               .arg(resident ? fmt::humanBytes(resident.value()) : QStringLiteral("n/a"));
    out.flush();

    logInfo(QString::fromLatin1(kLogCategory),
            QStringLiteral("Self-test %1: %2")
                .arg(passed ? QStringLiteral("passed") : QStringLiteral("failed"), reason));
}

}  // namespace pkg
