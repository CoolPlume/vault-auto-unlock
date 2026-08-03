import SwiftUI

@MainActor
final class FrontendModel: ObservableObject {
    let bridge: OPAFrontendBridge
    @Published private(set) var snapshot: OPAFrontendSnapshot

    @Published var passwordDraft = "" { didSet { synchronizeDraft() } }
    @Published var passwordConfirmation = "" { didSet { synchronizeDraft() } }
    @Published var replaceCredential = false { didSet { synchronizeDraft() } }
    @Published var loginUnlock = false { didSet { synchronizeDraft() } }
    @Published var residentStartup = false { didSet { synchronizeDraft() } }
    @Published var loginDelaySeconds = 20 { didSet { synchronizeDraft() } }
    @Published var unlockTimeoutSeconds = 90 { didSet { synchronizeDraft() } }
    @Published var closePreference = OPAFrontendClosePreference.ask {
        didSet { synchronizeDraft() }
    }
    @Published private(set) var passwordFocusRequest = 0
    @Published var showPlaintextRiskAcknowledgement = false
    @Published var retainDataDuringUninstall = false
    @Published private(set) var uninstallSummary = ""
    @Published private(set) var uninstallSucceeded = false
    @Published var showUninstallResult = false

    private var applyingSnapshot = false
    private var loaded = false

    init(bridge: OPAFrontendBridge) {
        self.bridge = bridge
        snapshot = OPAFrontendSnapshot()
        bridge.stateDidChange = { [weak self] value in
            dispatchPrecondition(condition: .onQueue(.main))
            guard let self else { return }
            self.applyingSnapshot = true
            self.snapshot = value.copy() as! OPAFrontendSnapshot
            if !self.snapshot.dirty {
                self.loginUnlock = self.snapshot.loginUnlock
                self.residentStartup = self.snapshot.residentStartup
                self.loginDelaySeconds = self.snapshot.loginDelaySeconds
                self.unlockTimeoutSeconds = self.snapshot.unlockTimeoutSeconds
                self.closePreference = self.snapshot.closePreference
                self.passwordDraft = ""
                self.passwordConfirmation = ""
                self.replaceCredential = false
            }
            self.loaded = true
            self.applyingSnapshot = false
        }
        bridge.passwordFocusRequested = { [weak self] in
            self?.requestPasswordFocus()
        }
        bridge.load()
    }

    convenience init(focusPassword: Bool) {
        self.init(bridge: OPAFrontendBridge(focusPassword: focusPassword))
    }

    func select(_ destination: OPAFrontendDestination) {
        bridge.select(destination)
    }

    func save() {
        synchronizeDraft()
        if (replaceCredential || loginUnlock) &&
            !snapshot.plaintextRiskAcknowledged {
            showPlaintextRiskAcknowledgement = true
            return
        }
        _ = bridge.saveDraft()
    }

    func acknowledgePlaintextRiskAndSave() {
        guard bridge.acknowledgePlaintextRisk() else { return }
        showPlaintextRiskAcknowledgement = false
        synchronizeDraft()
        _ = bridge.saveDraft()
    }

    func acknowledgeMigratedPlaintextRisk() {
        _ = bridge.acknowledgePlaintextRisk()
    }

    func prepareUninstall() {
        let result = bridge.prepareUninstallRetainingData(retainDataDuringUninstall)
        uninstallSummary = result.summary
        uninstallSucceeded = result.succeeded
        showUninstallResult = true
    }

    func completeSuccessfulUninstallPreparation() {
        guard uninstallSucceeded else { return }
        uninstallSucceeded = false
        bridge.uninstallDidComplete?()
    }

    func clearCredential() {
        bridge.clearCredential()
    }

    func requestPasswordFocus() {
        select(.automaticUnlock)
        replaceCredential = true
        passwordFocusRequest &+= 1
    }

    private func synchronizeDraft() {
        guard loaded, !applyingSnapshot else { return }
        bridge.updateDraft(withPassword: passwordDraft,
                           passwordConfirmation: passwordConfirmation,
                           replaceCredential: replaceCredential,
                           loginUnlock: loginUnlock,
                           residentStartup: residentStartup,
                           loginDelaySeconds: loginDelaySeconds,
                           unlockTimeoutSeconds: unlockTimeoutSeconds,
                           closePreference: closePreference)
    }

    var closePreferenceTitle: String {
        switch closePreference {
        case .ask: return String(localized: "每次询问")
        case .exit: return String(localized: "退出程序")
        case .resident: return String(localized: "驻留菜单栏")
        @unknown default: return String(localized: "每次询问")
        }
    }
}

@objc(OPAFrontendHostingFactory)
@MainActor
public final class OPAFrontendHostingFactory: NSObject {
    @objc(makeViewControllerWithBridge:focusPassword:)
    public static func makeViewController(with bridge: OPAFrontendBridge,
                                          focusPassword: Bool) -> NSViewController {
        let model = FrontendModel(bridge: bridge)
        if focusPassword {
            model.requestPasswordFocus()
        }
        return NSHostingController(
            rootView: ManagementView(model: model)
                .frame(minWidth: 760, minHeight: 520))
    }
}

struct ManagementView: View {
    @ObservedObject var model: FrontendModel
    @State private var selection: OPAFrontendDestination = .overview

    var body: some View {
        NavigationSplitView {
            List(selection: $selection) {
                Label("概览", systemImage: "gauge.with.dots.needle.67percent")
                    .tag(OPAFrontendDestination.overview)
                Label("自动解锁", systemImage: "lock.open.rotation")
                    .tag(OPAFrontendDestination.automaticUnlock)
                Label("驻留模式", systemImage: "menubar.arrow.up.rectangle")
                    .tag(OPAFrontendDestination.residentMode)
                Label("诊断与维护", systemImage: "stethoscope")
                    .tag(OPAFrontendDestination.diagnostics)
            }
            .navigationTitle("Vault Auto Unlock")
            .listStyle(.sidebar)
            .onChange(of: selection) { _, value in
                model.select(value)
            }
        } detail: {
            VStack(spacing: 0) {
                if model.snapshot.uiSmokeTestMode {
                    Label("隔离 UI 冒烟模式：不会读取真实设置或操作 1Password",
                          systemImage: "testtube.2")
                        .font(.callout.weight(.semibold))
                        .foregroundStyle(.orange)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 20)
                        .padding(.vertical, 10)
                        .background(.orange.opacity(0.12))
                }
                detailView
                    .frame(maxWidth: .infinity,
                           maxHeight: .infinity,
                           alignment: .topLeading)
            }
        }
        .onAppear {
            selection = model.snapshot.destination
        }
        .onReceive(model.$snapshot) { value in
            selection = value.destination
        }
    }

    @ViewBuilder
    private var detailView: some View {
        switch selection {
        case .overview:
            OverviewView(model: model)
        case .automaticUnlock:
            AutomaticUnlockView(model: model)
        case .residentMode:
            ResidentModeView(model: model)
        case .diagnostics:
            DiagnosticsView(model: model)
        @unknown default:
            OverviewView(model: model)
        }
    }
}

private struct OverviewView: View {
    @ObservedObject var model: FrontendModel

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 20) {
                if model.snapshot.compatibilityAdvisoryVisible {
                    CompatibilityAdvisory()
                }

                HStack(alignment: .top, spacing: 14) {
                    Image(systemName: model.snapshot.unlockRunning
                          ? "clock.fill"
                          : model.snapshot.settingsUsable ? "lock.shield.fill" : "exclamationmark.triangle.fill")
                        .font(.system(size: 30))
                        .foregroundStyle(model.snapshot.settingsUsable ? .teal : .orange)
                        .accessibilityHidden(true)
                    VStack(alignment: .leading, spacing: 6) {
                        Text(model.snapshot.overviewTitle)
                            .font(.title2.weight(.semibold))
                        Text(model.snapshot.overviewDetail)
                            .foregroundStyle(.secondary)
                    }
                }

                GroupBox("当前状态") {
                    VStack(alignment: .leading, spacing: 10) {
                        LabeledContent("1Password", value: model.snapshot.currentStateTitle)
                        LabeledContent("最近结果", value: model.snapshot.lastResult)
                        if !model.snapshot.lastError.isEmpty {
                            Text(model.snapshot.lastError)
                                .foregroundStyle(.orange)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                }

                HStack(spacing: 10) {
                    Button("刷新状态", systemImage: "arrow.clockwise") {
                        model.bridge.refresh()
                        model.bridge.startProbe()
                    }
                    .disabled(model.snapshot.probeRunning || model.snapshot.unlockRunning)
                    Button("手动解锁测试", systemImage: "lock.open.fill") {
                        model.bridge.startUnlock()
                    }
                    .buttonStyle(.borderedProminent)
                    .disabled(!model.snapshot.savedCredentialPresent ||
                              !model.snapshot.plaintextRiskAcknowledged ||
                              model.snapshot.dirty ||
                              model.snapshot.unlockRunning ||
                              model.snapshot.probeRunning)
                    if model.snapshot.unlockRunning {
                        Button("取消", systemImage: "xmark") {
                            model.bridge.cancelUnlock()
                        }
                    }
                }
            }
            .padding(28)
        }
        .navigationTitle("概览")
    }
}

private struct AutomaticUnlockView: View {
    @ObservedObject var model: FrontendModel
    @FocusState private var passwordFocused: Bool
    @State private var handledPasswordFocusRequest = 0

    var body: some View {
        Form {
            Section {
                Toggle("替换已保存密码", isOn: $model.replaceCredential)
                SecureField("1Password 账户密码", text: $model.passwordDraft)
                    .disabled(!model.replaceCredential)
                    .focused($passwordFocused)
                SecureField("再次输入密码", text: $model.passwordConfirmation)
                    .disabled(!model.replaceCredential)
                if model.replaceCredential &&
                    !model.passwordDraft.isEmpty &&
                    model.passwordDraft != model.passwordConfirmation {
                    Text("两次输入的密码不一致。")
                        .foregroundStyle(.orange)
                }
                Text("密码保存在本地 Settings File。当前版本不提供 Credential-at-Rest Protection。")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                Button("清除已保存密码", systemImage: "trash") {
                    model.clearCredential()
                }
                .disabled(!model.snapshot.savedCredentialPresent || model.snapshot.unlockRunning)
                if model.snapshot.savedCredentialPresent &&
                    !model.snapshot.plaintextRiskAcknowledged {
                    Label("使用这份已保存或已迁移的密码前，必须确认明文存储风险。",
                          systemImage: "exclamationmark.shield.fill")
                        .foregroundStyle(.orange)
                    Button("我已了解风险，允许使用已保存密码") {
                        model.acknowledgeMigratedPlaintextRisk()
                    }
                }
            } header: {
                Text("凭据")
            }

            Section("登录与常驻") {
                Toggle("登录后自动解锁", isOn: $model.loginUnlock)
                Toggle("登录后驻留菜单栏", isOn: $model.residentStartup)
                Stepper(value: $model.loginDelaySeconds, in: 0...600, step: 5) {
                    LabeledContent(
                        "登录延迟",
                        value: String(localized: "\(model.loginDelaySeconds) 秒"))
                }
                Stepper(value: $model.unlockTimeoutSeconds, in: 10...180, step: 5) {
                    LabeledContent(
                        "解锁超时",
                        value: String(localized: "\(model.unlockTimeoutSeconds) 秒"))
                }
                Picker("关闭管理窗口时", selection: $model.closePreference) {
                    Text("每次询问").tag(OPAFrontendClosePreference.ask)
                    Text("退出程序").tag(OPAFrontendClosePreference.exit)
                    Text("驻留菜单栏").tag(OPAFrontendClosePreference.resident)
                }
            }

            Section {
                HStack {
                    Button("保存并应用", systemImage: "checkmark.circle.fill") {
                        model.save()
                    }
                    .buttonStyle(.borderedProminent)
                    .disabled(model.snapshot.unlockRunning ||
                              model.replaceCredential && model.passwordDraft.isEmpty ||
                              model.replaceCredential &&
                              model.passwordDraft != model.passwordConfirmation ||
                              model.loginUnlock &&
                              !model.snapshot.savedCredentialPresent &&
                              !model.replaceCredential)
                    if model.snapshot.dirty {
                        Text(model.snapshot.draftValid ? "有未保存修改" : "请修正设置")
                            .foregroundStyle(model.snapshot.draftValid ? Color.secondary : Color.orange)
                    }
                }
            }
        }
        .formStyle(.grouped)
        .padding(20)
        .navigationTitle("自动解锁")
        .onAppear {
            focusPasswordIfNeeded(model.passwordFocusRequest)
        }
        .onChange(of: model.passwordFocusRequest) { _, value in
            focusPasswordIfNeeded(value)
        }
        .alert("明文密码风险确认",
               isPresented: $model.showPlaintextRiskAcknowledgement) {
            Button("取消", role: .cancel) {}
            Button("我已了解并继续保存") {
                model.acknowledgePlaintextRiskAndSave()
            }
        } message: {
            Text("保存或使用密码前必须确认：Vault Auto Unlock 会把 1Password 账户密码以明文存入当前用户的 Application Support 目录。获得你账户文件访问权的其他软件可能读取它。")
        }
    }

    private func focusPasswordIfNeeded(_ request: Int) {
        guard request != 0, request != handledPasswordFocusRequest else { return }
        handledPasswordFocusRequest = request
        DispatchQueue.main.async {
            passwordFocused = true
        }
    }
}

private struct ResidentModeView: View {
    @ObservedObject var model: FrontendModel

    var body: some View {
        Form {
            Section("登录后驻留菜单栏") {
                Toggle("登录后驻留菜单栏", isOn: $model.residentStartup)
                Text("关闭管理窗口时可以选择退出程序，或仅保留菜单栏入口。")
                    .foregroundStyle(.secondary)
                Button("保存设置", systemImage: "checkmark.circle") {
                    model.save()
                }
                .buttonStyle(.borderedProminent)
                .disabled(model.snapshot.unlockRunning)
            }
        }
        .formStyle(.grouped)
        .padding(20)
        .navigationTitle("驻留模式")
    }
}

private struct DiagnosticsView: View {
    @ObservedObject var model: FrontendModel
    @State private var confirmUninstallPreparation = false

    var body: some View {
        Form {
            Section("权限") {
                LabeledContent("辅助功能", value: accessibilityStatus)
                HStack {
                    Button("刷新权限", systemImage: "arrow.clockwise") {
                        model.bridge.refresh()
                    }
                    if !model.snapshot.accessibilityGranted {
                        Button("打开系统设置", systemImage: "gear") {
                            if model.snapshot.accessibilityFirstAuthorizationRequired {
                                model.bridge.requestAccessibilityAuthorization()
                            }
                            model.bridge.openAccessibilitySettings()
                        }
                    }
                }
            }
            Section("登录项") {
                LabeledContent("状态", value: startupStatus)
                if !model.snapshot.startupDiagnostic.isEmpty {
                    Text(model.snapshot.startupDiagnostic)
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                }
                HStack {
                    Button("修复登录项", systemImage: "wrench.and.screwdriver") {
                        model.bridge.repairStartup()
                    }
                    .disabled(!model.snapshot.settingsUsable || model.snapshot.unlockRunning)
                    Button("打开登录项设置", systemImage: "gear") {
                        model.bridge.openStartupSettings()
                    }
                }
            }
            Section("维护") {
                LabeledContent("版本", value: model.snapshot.displayVersion)
                Button("重置设置", systemImage: "arrow.counterclockwise") {
                    model.bridge.resetSettings()
                }
                .disabled(model.snapshot.unlockRunning)
            }
            Section("准备卸载") {
                Text("准备卸载会先关闭登录后自动解锁和驻留启动。默认只删除本应用已知的设置、明文密码、最近结果与风险确认；未知文件永不删除。")
                    .foregroundStyle(.secondary)
                Toggle("保留 Vault Auto Unlock 应用数据",
                       isOn: $model.retainDataDuringUninstall)
                Button("准备卸载…", systemImage: "shippingbox.and.arrow.backward") {
                    confirmUninstallPreparation = true
                }
                .disabled(model.snapshot.unlockRunning ||
                          model.snapshot.probeRunning ||
                          model.snapshot.dirty)
                Text("macOS 不允许应用自行移除辅助功能授权。准备成功后，确认结果会自动打开“应用程序”并退出 Vault Auto Unlock；请将应用移到废纸篓，并在“系统设置 > 隐私与安全性 > 辅助功能”中手动移除授权。")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                HStack {
                    Button("打开辅助功能设置", systemImage: "gear") {
                        model.bridge.openAccessibilitySettings()
                    }
                    Button("打开应用程序", systemImage: "folder") {
                        model.bridge.openApplicationsFolder()
                    }
                }
            }
        }
        .formStyle(.grouped)
        .padding(20)
        .navigationTitle("诊断与维护")
        .confirmationDialog(
            model.retainDataDuringUninstall
                ? "关闭启动行为并保留应用数据？"
                : "关闭启动行为并删除已知应用数据？",
            isPresented: $confirmUninstallPreparation,
            titleVisibility: .visible) {
                Button("继续准备卸载", role: .destructive) {
                    model.prepareUninstall()
                }
                Button("取消", role: .cancel) {}
            }
        .alert("卸载准备结果", isPresented: $model.showUninstallResult) {
            if model.uninstallSucceeded {
                Button("打开应用程序并退出") {
                    model.completeSuccessfulUninstallPreparation()
                }
            } else {
                Button("好") {}
            }
        } message: {
            Text(model.uninstallSummary)
        }
    }

    private var accessibilityStatus: String {
        if model.snapshot.accessibilityGranted { return String(localized: "已授予") }
        if model.snapshot.accessibilityRecoveryRequired { return String(localized: "需要修复") }
        if model.snapshot.accessibilityFirstAuthorizationRequired { return String(localized: "需要首次授权") }
        return String(localized: "未读取")
    }

    private var startupStatus: String {
        if !model.snapshot.startupInspected { return String(localized: "尚未检查") }
        if !model.snapshot.startupAvailable { return String(localized: "不可用") }
        if model.snapshot.startupMatches { return String(localized: "与设置一致") }
        return model.snapshot.startupPresent
            ? String(localized: "与设置不一致")
            : String(localized: "未注册")
    }
}

private struct CompatibilityAdvisory: View {
    var body: some View {
        Label {
            Text("当前为 macOS 15 Sequoia 兼容运行路径：会继续运行，但本发布未对该系统进行兼容性验证。macOS 26 Tahoe 及更高版本才是验证基线。")
        } icon: {
            Image(systemName: "info.circle.fill")
        }
        .font(.callout)
        .foregroundStyle(.secondary)
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(.thinMaterial, in: RoundedRectangle(cornerRadius: 8))
    }
}
