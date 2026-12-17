#include "overview_controller.h"
#include "core/detection.h"
#include "core/vcfg.h"
#include "core/actions.h"
#include "core/i18n.h"
#include "package_controller.h"
#include <QUrl>
#include <optional>
#include <string>

namespace srp::gui {

static OverviewController* s_overviewInstance = nullptr;

static QString normalizeFolderInput(const QString& path) {
    QString clean = path.trimmed();
    if (clean.startsWith("file://", Qt::CaseInsensitive)) {
        clean = QUrl(clean).toLocalFile();
    }
    while (clean.size() > 1 && (clean.endsWith('/') || clean.endsWith('\\'))) {
        if (clean.size() == 3 && clean[1] == ':') break;
        clean.chop(1);
    }
    return clean;
}

OverviewController::OverviewController(QObject* parent)
    : QObject(parent) {
    s_overviewInstance = this;
    m_currentLang = (srp::core::currentLanguage() == srp::core::Language::ZhCN) ? "zh" : "en";
    if (auto* packages = PackageController::instance())
        connect(packages, &PackageController::packageChanged, this,
            [this](const QString& id) { if (id == "srp-cfg") checkSrpInstalled(); });
    refresh();
}

OverviewController::~OverviewController() {
    if (s_overviewInstance == this) {
        s_overviewInstance = nullptr;
    }
}

OverviewController* OverviewController::instance() {
    return s_overviewInstance;
}

void OverviewController::refresh() {
    refreshWithSteamPath();
}

void OverviewController::refreshWithSteamPath(const QString& steamPathOverride) {
    m_isScanning = true;
    emit isScanningChanged();

    const std::optional<std::string> overridePath = steamPathOverride.isEmpty()
        ? std::nullopt
        : std::optional<std::string>(steamPathOverride.toStdString());
    auto res = srp::core::detectAll(overridePath);

    m_steamPath = res.steamPath ? QString::fromStdString(*res.steamPath) : QString();
    m_gamePath = res.cs2InstallDir ? QString::fromStdString(*res.cs2InstallDir) : QString();
    m_cs2Version = res.cs2Version ? QString::fromStdString(*res.cs2Version) : QString();
    m_cfgPath = res.cs2CfgPath ? QString::fromStdString(*res.cs2CfgPath) : QString();
    m_userCfgPath = res.userCfgPath ? QString::fromStdString(*res.userCfgPath) : QString();
    m_annotationsPath = res.annotationsPath ? QString::fromStdString(*res.annotationsPath) : QString();

    switch (res.cs2InstallState) {
        case srp::core::Cs2InstallState::Installed:
            m_cs2Status = "Installed";
            break;
        case srp::core::Cs2InstallState::NeedsUpdate:
            m_cs2Status = "NeedsUpdate";
            break;
        case srp::core::Cs2InstallState::NotInstalled:
            m_cs2Status = "NotInstalled";
            break;
    }

    m_usersList.clear();
    for (const auto& u : res.steamUsers) {
        QVariantMap map;
        map["name"] = QString::fromStdString(u.personaName.value_or(u.accountId));
        map["accountId"] = QString::fromStdString(u.accountId);
        map["steamId64"] = QString::fromStdString(u.steamId64);
        map["avatar"] = u.avatarPath.empty() ? QString() : QUrl::fromLocalFile(QString::fromStdString(u.avatarPath)).toString();
        m_usersList.append(map);
    }
    emit usersListChanged();

    if (res.currentUser) {
        m_currentUserName = QString::fromStdString(res.currentUser->personaName.value_or(res.currentUser->accountId));
        m_currentAccountId = QString::fromStdString(res.currentUser->accountId);
        m_currentUserAvatar = res.currentUser->avatarPath.empty() ? QString() : QUrl::fromLocalFile(QString::fromStdString(res.currentUser->avatarPath)).toString();
    } else if (!res.steamUsers.empty()) {
        m_currentUserName = QString::fromStdString(res.steamUsers[0].personaName.value_or(res.steamUsers[0].accountId));
        m_currentAccountId = QString::fromStdString(res.steamUsers[0].accountId);
        m_currentUserAvatar = res.steamUsers[0].avatarPath.empty() ? QString() : QUrl::fromLocalFile(QString::fromStdString(res.steamUsers[0].avatarPath)).toString();
    } else {
        m_currentUserName.clear();
        m_currentAccountId.clear();
        m_currentUserAvatar.clear();
    }
    emit accountChanged();

    emit detectionChanged();
    checkSrpInstalled();
    loadConvars();

    m_isScanning = false;
    emit isScanningChanged();
}

void OverviewController::redetectPaths() {
    // Full refresh: users, account and user/annotation paths must not stay stale.
    refresh();
    emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.path_detect_done")));
}

bool OverviewController::checkSrpInstalled() {
    bool installed = !m_cfgPath.isEmpty() && srp::core::isSrpInstalled(m_cfgPath.toStdString());
    if (m_isSrpInstalled != installed) {
        m_isSrpInstalled = installed;
    }
    emit srpInstallStateChanged();
    return m_isSrpInstalled;
}

bool OverviewController::installSrp() {
    if (m_cfgPath.isEmpty()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.invalid_cfg_dir")));
        return false;
    }
    if (auto* packages = PackageController::instance(); packages && packages->busy()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("pkg.busy")));
        return false;
    }
    const auto result = srp::core::installSrp(m_cfgPath.toStdString());
    checkSrpInstalled();
    if (result.success) {
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.install_srp_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr(result.error)));
    }
    return result.success;
}

bool OverviewController::uninstallSrp() {
    if (m_cfgPath.isEmpty()) return false;
    const auto result = srp::core::uninstallSrp(m_cfgPath.toStdString());
    checkSrpInstalled();
    loadConvars();
    if (result.success) {
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.uninstall_srp_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr(result.error)));
    }
    return result.success;
}

void OverviewController::installAndResetValve() {
    if (installSrp()) {
        resetValveBaseline();
    }
}

void OverviewController::reloadConvars() {
    loadConvars();
    emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.convars_refreshed")));
}

void OverviewController::switchAccount(const QString& accountId) {
    if (accountId.isEmpty() || accountId == m_currentAccountId) {
        return;
    }

    for (const auto& var : m_usersList) {
        auto map = var.toMap();
        if (map["accountId"].toString() == accountId) {
            m_currentAccountId = accountId;
            m_currentUserName = map["name"].toString();
            m_currentUserAvatar = map["avatar"].toString();
            break;
        }
    }

    if (!m_steamPath.isEmpty()) {
        auto newPath = srp::core::detectUserCfgPath(m_steamPath.toStdString(), accountId.toStdString());
        m_userCfgPath = newPath ? QString::fromStdString(*newPath) : QString();
    }

    emit accountChanged();
    emit detectionChanged();
    loadConvars();

    emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.account_switched")) + m_currentUserName);
}

void OverviewController::loadConvars() {
    if (m_userCfgPath.isEmpty()) {
        m_totalConvars = 0;
        m_totalBindings = 0;
    } else {
        auto summary = srp::core::inspectConvars(m_userCfgPath.toStdString());
        m_totalConvars = static_cast<int>(summary.totalCount);
        m_totalBindings = static_cast<int>(summary.totalBindings);
    }
    emit convarsChanged();
}

void OverviewController::launchGame() {
    bool ok = srp::core::launchCs2();
    if (ok) {
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.launch_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.launch_failed")));
    }
}

void OverviewController::resetValveBaseline() {
    if (!checkSrpInstalled()) {
        emit promptInstallSrp();
        return;
    }
    resetValveBaselineDirect();
}

void OverviewController::resetValveBaselineDirect() {
    const auto result = srp::core::resetValveBaseline(m_cfgPath.toStdString(), m_userCfgPath.toStdString());
    if (result.success) {
        loadConvars();
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.reset_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr(result.error)));
    }
}

void OverviewController::openCfgFolder() {
    if (m_cfgPath.isEmpty()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.open_folder_failed")));
        return;
    }
    openPath(m_cfgPath);
}

void OverviewController::openUserFolder() {
    if (m_userCfgPath.isEmpty()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.open_folder_failed")));
        return;
    }
    openPath(m_userCfgPath);
}

void OverviewController::openPath(const QString& path) {
    if (path.isEmpty()) return;
    srp::core::openFolderInExplorer(path.toStdString());
}

void OverviewController::setSteamPath(const QString& path) {
    const QString clean = normalizeFolderInput(path);
    if (clean.isEmpty()) {
        return;
    }
    refreshWithSteamPath(clean);
    emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.steam_path_updated")) + clean);
}

void OverviewController::setGamePath(const QString& path) {
    const QString clean = normalizeFolderInput(path);
    if (clean.isEmpty()) {
        return;
    }
    m_gamePath = clean;
    m_cfgPath = QString::fromStdString(srp::core::cs2CfgPathForInstallDir(clean.toStdString()));
    m_annotationsPath = QString::fromStdString(srp::core::cs2AnnotationsPathForInstallDir(clean.toStdString()));
    m_cs2Status = "Installed";
    emit detectionChanged();
    checkSrpInstalled();
    loadConvars();
    emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.game_path_updated")) + clean);
}

void OverviewController::cleanAllConvars() {
    if (m_userCfgPath.isEmpty()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.open_folder_failed")));
        return;
    }
    const auto result = srp::core::cleanAllConvars(m_userCfgPath.toStdString());
    if (result.success) {
        loadConvars();
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.clean_all_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr(result.error)));
    }
}

void OverviewController::cleanAllKeybinds() {
    if (m_userCfgPath.isEmpty()) {
        emit messageNotify(false, QString::fromStdString(srp::core::tr("feedback.open_folder_failed")));
        return;
    }
    const auto result = srp::core::cleanAllKeybinds(m_userCfgPath.toStdString());
    if (result.success) {
        loadConvars();
        emit messageNotify(true, QString::fromStdString(srp::core::tr("feedback.clean_keybinds_success")));
    } else {
        emit messageNotify(false, QString::fromStdString(srp::core::tr(result.error)));
    }
}

void OverviewController::toggleLanguage() { setLanguage(m_currentLang == "zh" ? "en" : "zh"); }
void OverviewController::setLanguage(const QString& language) {
    if((language!="zh"&&language!="en")||language==m_currentLang)return;
    m_currentLang=language;
    srp::core::setLanguage(language=="en"?srp::core::Language::EnUS:srp::core::Language::ZhCN);
    emit languageChanged();
}

QString OverviewController::tr(const QString& key, const QString& langDependency) const {
    Q_UNUSED(langDependency);
    return QString::fromStdString(srp::core::tr(key.toStdString()));
}

} // namespace srp::gui
