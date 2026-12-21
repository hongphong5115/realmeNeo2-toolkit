package org.susfs.manager

import android.app.Activity
import android.content.Context
import android.os.Bundle
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon as M3Icon
import androidx.compose.material3.IconButton as M3IconButton
import androidx.compose.material3.LargeTopAppBar
import androidx.compose.material3.LinearProgressIndicator as M3Progress
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Scaffold as M3Scaffold
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TopAppBarDefaults
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.topjohnwu.superuser.Shell
import kotlinx.coroutines.launch
import org.susfs.manager.data.*
import org.susfs.manager.ui.*
import org.susfs.manager.ui.theme.LocalUiMode
import org.susfs.manager.ui.theme.SuSFSThemeHost
import top.yukonga.miuix.kmp.basic.Icon as MiuixIcon
import top.yukonga.miuix.kmp.basic.IconButton as MiuixIconButton
import top.yukonga.miuix.kmp.basic.LinearProgressIndicator as MiuixProgress
import top.yukonga.miuix.kmp.basic.MiuixScrollBehavior
import top.yukonga.miuix.kmp.basic.Scaffold as MiuixScaffold
import top.yukonga.miuix.kmp.basic.Text as MiuixText
import top.yukonga.miuix.kmp.basic.TopAppBar as MiuixTopAppBar
import top.yukonga.miuix.kmp.preference.OverlayDropdownPreference
import top.yukonga.miuix.kmp.theme.MiuixTheme
import top.yukonga.miuix.kmp.utils.overScrollVertical
import top.yukonga.miuix.kmp.utils.scrollEndHaptic

class MainActivity : ComponentActivity() {
    companion object {
        init {
            Shell.enableVerboseLogging = false
            Shell.setDefaultBuilder(
                Shell.Builder.create()
                    .setFlags(Shell.FLAG_MOUNT_MASTER)
                    .setTimeout(10)
            )
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        val prefs = getSharedPreferences("susfs_ui", Context.MODE_PRIVATE)
        val savedMode = runCatching {
            UiMode.valueOf(prefs.getString("ui_mode", UiMode.Miuix.name) ?: UiMode.Miuix.name)
        }.getOrDefault(UiMode.Miuix)

        setContent {
            var uiMode by remember { mutableStateOf(savedMode) }
            SuSFSThemeHost(uiMode = uiMode) {
                SuSFSApp(
                    uiMode = uiMode,
                    onToggleUiMode = {
                        val next = if (uiMode == UiMode.Miuix) UiMode.Material else UiMode.Miuix
                        uiMode = next
                        prefs.edit().putString("ui_mode", next.name).apply()
                    }
                )
            }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun SuSFSApp(
    uiMode: UiMode,
    onToggleUiMode: () -> Unit,
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()

    var hasRoot by remember { mutableStateOf(true) }
    var isLoading by remember { mutableStateOf(false) }
    var selectedTab by remember { mutableStateOf(SuSFSTab.BASIC_SETTINGS) }
    var runtime by remember { mutableStateOf(SuSFSRuntimeInfo()) }
    var config by remember { mutableStateOf(SuSFSConfigModel()) }
    var apps by remember { mutableStateOf<List<AppEntry>>(emptyList()) }

    // Dialog states
    var showSlotDlg by remember { mutableStateOf(false) }
    var showResetAllDlg by remember { mutableStateOf(false) }
    var pathDlgState by remember { mutableStateOf<Triple<String, String, (String) -> Unit>?>(null) }
    var pathDlgWarning by remember { mutableStateOf<String?>(null) }
    var appPickerState by remember { mutableStateOf<Triple<String, Set<String>, (Set<String>) -> Unit>?>(null) }
    var kstatStaticEdit by remember { mutableStateOf<Pair<Boolean, String?>>(false to null) }
    var resetDlgState by remember { mutableStateOf<Triple<String, String, () -> Unit>?>(null) }
    var pendingRestore by remember { mutableStateOf<Pair<BackupPreview, ByteArray>?>(null) }

    fun toast(msg: String) = Toast.makeText(context, msg, Toast.LENGTH_SHORT).show()

    fun reloadAll() {
        scope.launch {
            isLoading = true
            hasRoot = SuSFSBackend.hasRoot()
            if (hasRoot) {
                runtime = SuSFSBackend.loadStatus()
                config = SuSFSBackend.loadConfig()
            }
            if (apps.isEmpty()) {
                apps = SuSFSBackend.loadInstalledApps(context)
            }
            isLoading = false
        }
    }

    fun persist(next: SuSFSConfigModel, applyLive: Boolean) {
        config = next
        scope.launch {
            isLoading = true
            val ok = SuSFSBackend.saveConfig(next, applyLive = applyLive && runtime.loaded)
            if (!ok) toast(context.getString(R.string.susfs_command_failed))
            if (applyLive) runtime = SuSFSBackend.loadStatus()
            isLoading = false
        }
    }

    LaunchedEffect(Unit) { reloadAll() }

    val hasOpenDialog = showSlotDlg || showResetAllDlg || pathDlgState != null ||
        appPickerState != null || kstatStaticEdit.first || resetDlgState != null || pendingRestore != null
    BackHandler(enabled = !hasOpenDialog) {
        (context as? Activity)?.finish()
    }

    // ---- Dialogs ----
    SlotInfoDialog(
        show = showSlotDlg,
        runtime = runtime,
        onDismiss = { showSlotDlg = false },
        onUseUname = { config = config.copy(unameValue = it); toast(context.getString(R.string.susfs_slot_value_filled)) },
        onUseBuildTime = { config = config.copy(buildTimeValue = it); toast(context.getString(R.string.susfs_slot_value_filled)) },
    )

    NativeDialog(
        show = showResetAllDlg,
        title = stringResource(R.string.susfs_reset_confirm_title),
        onDismiss = { showResetAllDlg = false },
        confirmText = stringResource(R.string.confirm),
        onConfirm = {
            showResetAllDlg = false
            scope.launch {
                isLoading = true
                SuSFSBackend.resetAll()
                config = SuSFSBackend.loadConfig()
                runtime = SuSFSBackend.loadStatus()
                isLoading = false
            }
        }
    ) {
        MiuixText(stringResource(R.string.susfs_reset_confirm_msg), style = MiuixTheme.textStyles.body2)
    }

    pathDlgState?.let { (title, initVal, onSave) ->
        PathInputDialog(
            show = true,
            title = title,
            label = stringResource(R.string.susfs_path_label),
            initialValue = initVal,
            warning = pathDlgWarning,
            onDismiss = { pathDlgState = null; pathDlgWarning = null },
            onSave = { pathDlgState = null; pathDlgWarning = null; onSave(it) },
        )
    }

    appPickerState?.let { (title, initSel, onDone) ->
        AppMultiSelectDialog(
            show = true,
            title = title,
            apps = apps,
            initialSelected = initSel,
            onDismiss = { appPickerState = null },
            onConfirm = { appPickerState = null; onDone(it) },
        )
    }

    KstatStaticDialog(
        show = kstatStaticEdit.first,
        initialLine = kstatStaticEdit.second,
        onDismiss = { kstatStaticEdit = false to null },
        onSave = { newLine ->
            val old = kstatStaticEdit.second
            kstatStaticEdit = false to null
            val updated = (if (old != null) config.kstatConfigs - old else config.kstatConfigs) + newLine
            persist(config.copy(kstatConfigs = updated), applyLive = true)
        }
    )

    resetDlgState?.let { (title, msg, onOk) ->
        NativeDialog(
            show = true,
            title = title,
            onDismiss = { resetDlgState = null },
            confirmText = stringResource(R.string.confirm),
            onConfirm = { resetDlgState = null; onOk() },
        ) {
            MiuixText(msg, style = MiuixTheme.textStyles.body2)
        }
    }

    RestoreConfirmDialog(
        preview = pendingRestore?.first,
        onDismiss = { pendingRestore = null },
        onConfirm = {
            val pair = pendingRestore ?: return@RestoreConfirmDialog
            pendingRestore = null
            scope.launch {
                isLoading = true
                val ok = SuSFSBackend.restoreFromBytes(pair.first, pair.second)
                if (ok) {
                    config = SuSFSBackend.loadConfig()
                    runtime = SuSFSBackend.loadStatus()
                    toast(context.getString(R.string.susfs_restore_success))
                } else {
                    toast(context.getString(R.string.susfs_restore_failed, "apply error"))
                }
                isLoading = false
            }
        }
    )

    val tabLabels = SuSFSTab.entries.map { stringResource(it.displayNameRes) }

    val tabBody: @Composable ColumnScope.() -> Unit = {
        if (!hasRoot) {
            NativeCard {
                Box(modifier = Modifier.padding(16.dp)) {
                    MiuixText(stringResource(R.string.root_required), color = MiuixTheme.colorScheme.error)
                }
            }
        }
        when (selectedTab) {
            SuSFSTab.BASIC_SETTINGS -> BasicSettingsTab(
                config = config,
                runtime = runtime,
                isLoading = isLoading,
                onUnameDraft = { config = config.copy(unameValue = it) },
                onBuildTimeDraft = { config = config.copy(buildTimeValue = it) },
                onExecLocationChange = { persist(config.copy(executeInPostFsData = it), applyLive = false) },
                onApplyBasic = { persist(config, applyLive = true) },
                onShowSlotInfo = { showSlotDlg = true },
                onPickCmdlineUri = { uri ->
                    scope.launch {
                        isLoading = true
                        val saved = SuSFSBackend.installCmdlineFromUri(context, uri)
                        isLoading = false
                        if (saved != null) persist(config.copy(cmdlineOrBootconfigPath = saved), applyLive = true)
                        else toast(context.getString(R.string.susfs_command_failed))
                    }
                },
                onClearCmdline = { persist(config.copy(cmdlineOrBootconfigPath = ""), applyLive = true) },
                onBackupToUri = { uri ->
                    scope.launch {
                        isLoading = true
                        val ok = SuSFSBackend.exportBackupToUri(context, uri, config, runtime.version)
                        isLoading = false
                        toast(
                            if (ok) context.getString(R.string.susfs_backup_success, "OK")
                            else context.getString(R.string.susfs_backup_failed, "I/O error")
                        )
                    }
                },
                onRestorePickUri = { uri ->
                    scope.launch {
                        isLoading = true
                        val inspected = SuSFSBackend.inspectBackupUri(context, uri)
                        isLoading = false
                        if (inspected != null) pendingRestore = inspected
                        else toast(context.getString(R.string.susfs_restore_failed, "invalid file"))
                    }
                },
                onResetAll = { showResetAllDlg = true },
            )

            SuSFSTab.FEATURE_TOGGLES -> FeatureTogglesTab(
                config = config,
                isLoading = isLoading,
                onUpdate = { next, live -> persist(next, applyLive = live) },
            )

            SuSFSTab.SUS_PATHS -> SusPathsTab(
                paths = config.susPaths,
                apps = apps,
                isLoading = isLoading,
                onAddPath = {
                    pathDlgWarning = null
                    pathDlgState = Triple(context.getString(R.string.susfs_add_sus_path), "") { p ->
                        persist(config.copy(susPaths = config.susPaths + p), applyLive = true)
                    }
                },
                onAddAppPath = {
                    appPickerState = Triple(context.getString(R.string.susfs_add_app_path), emptySet()) { pkgs ->
                        val added = pkgs.flatMap { listOf("/sdcard/Android/data/$it", "/sdcard/Android/obb/$it") }
                        persist(config.copy(susPaths = config.susPaths + added), applyLive = true)
                    }
                },
                onEditPath = { old ->
                    pathDlgWarning = null
                    pathDlgState = Triple(context.getString(R.string.susfs_edit_sus_path), old) { np ->
                        persist(config.copy(susPaths = (config.susPaths - old) + np), applyLive = true)
                    }
                },
                onRemovePaths = { rm ->
                    persist(config.copy(susPaths = config.susPaths - rm.toSet()), applyLive = true)
                },
                onReset = {
                    resetDlgState = Triple(
                        context.getString(R.string.susfs_reset_paths_title),
                        context.getString(R.string.susfs_reset_paths_message),
                    ) { persist(config.copy(susPaths = emptySet()), applyLive = true) }
                },
            )

            SuSFSTab.SUS_PATH_UID_FILTER -> UidFilterTab(
                title = stringResource(R.string.susfs_sus_path_uid_filter),
                description = stringResource(R.string.susfs_sus_path_uid_filter_description),
                warning = stringResource(R.string.susfs_sus_path_uid_filter_warning),
                appsHeader = stringResource(R.string.susfs_sus_path_uid_filter_apps),
                emptyMessage = stringResource(R.string.susfs_sus_path_uid_filter_empty),
                selectLabel = stringResource(R.string.susfs_sus_path_uid_filter_select),
                clearLabel = stringResource(R.string.susfs_sus_path_uid_filter_clear),
                icon = Icons.Default.VisibilityOff,
                packages = config.susPathUidFilter,
                apps = apps,
                isLoading = isLoading,
                onSelectApps = {
                    appPickerState = Triple(context.getString(R.string.susfs_sus_path_uid_filter_select), config.susPathUidFilter) { sel ->
                        config = config.copy(susPathUidFilter = sel)
                    }
                },
                onApply = { persist(config, applyLive = true) },
                onClear = { persist(config.copy(susPathUidFilter = emptySet()), applyLive = true) },
            )

            SuSFSTab.SUS_LOOP_PATHS -> {
                DescriptionCard(
                    title = stringResource(R.string.sus_loop_paths_description_title),
                    description = stringResource(R.string.sus_loop_paths_description_text),
                    warning = stringResource(R.string.susfs_loop_path_restriction_warning),
                )
                if (config.susLoopPaths.isEmpty()) {
                    EmptyStateCard(stringResource(R.string.susfs_no_loop_paths_configured))
                } else {
                    SectionHeader(stringResource(R.string.loop_paths_section), Icons.Default.Loop, config.susLoopPaths.size)
                    config.susLoopPaths.sorted().forEach { p ->
                        PathItemCard(
                            path = p,
                            icon = Icons.Default.Loop,
                            isLoading = isLoading,
                            onEdit = {
                                pathDlgWarning = context.getString(R.string.susfs_loop_path_restriction_warning)
                                pathDlgState = Triple(context.getString(R.string.susfs_edit_sus_loop_path), p) { np ->
                                    persist(config.copy(susLoopPaths = (config.susLoopPaths - p) + np), applyLive = true)
                                }
                            },
                            onDelete = { persist(config.copy(susLoopPaths = config.susLoopPaths - p), applyLive = true) },
                        )
                    }
                }
                BottomActionButtons(
                    primaryText = stringResource(R.string.add_loop_path),
                    onPrimary = {
                        pathDlgWarning = context.getString(R.string.susfs_loop_path_restriction_warning)
                        pathDlgState = Triple(context.getString(R.string.susfs_add_sus_loop_path), "") { np ->
                            persist(config.copy(susLoopPaths = config.susLoopPaths + np), applyLive = true)
                        }
                    },
                    isLoading = isLoading,
                )
                if (config.susLoopPaths.isNotEmpty()) {
                    ResetActionButton(stringResource(R.string.susfs_reset_loop_paths_title), {
                        resetDlgState = Triple(
                            context.getString(R.string.susfs_reset_loop_paths_title),
                            context.getString(R.string.susfs_reset_loop_paths_message),
                        ) { persist(config.copy(susLoopPaths = emptySet()), applyLive = true) }
                    }, enabled = !isLoading)
                }
            }

            SuSFSTab.SUS_MAPS -> {
                DescriptionCard(
                    title = stringResource(R.string.sus_maps_description_title),
                    description = stringResource(R.string.sus_maps_description_text),
                )
                if (config.susMaps.isEmpty()) {
                    EmptyStateCard(stringResource(R.string.susfs_no_sus_maps_configured))
                } else {
                    SectionHeader(stringResource(R.string.sus_maps_section), Icons.Default.Layers, config.susMaps.size)
                    config.susMaps.sorted().forEach { p ->
                        PathItemCard(
                            path = p,
                            icon = Icons.Default.Layers,
                            isLoading = isLoading,
                            onEdit = {
                                pathDlgWarning = null
                                pathDlgState = Triple(context.getString(R.string.susfs_edit_sus_map), p) { np ->
                                    persist(config.copy(susMaps = (config.susMaps - p) + np), applyLive = true)
                                }
                            },
                            onDelete = { persist(config.copy(susMaps = config.susMaps - p), applyLive = true) },
                        )
                    }
                }
                BottomActionButtons(
                    primaryText = stringResource(R.string.susfs_add_sus_map),
                    onPrimary = {
                        pathDlgWarning = null
                        pathDlgState = Triple(context.getString(R.string.susfs_add_sus_map), "") { np ->
                            persist(config.copy(susMaps = config.susMaps + np), applyLive = true)
                        }
                    },
                    isLoading = isLoading,
                )
                if (config.susMaps.isNotEmpty()) {
                    ResetActionButton(stringResource(R.string.susfs_reset_sus_maps_title), {
                        resetDlgState = Triple(
                            context.getString(R.string.susfs_reset_sus_maps_title),
                            context.getString(R.string.susfs_reset_sus_maps_message),
                        ) { persist(config.copy(susMaps = emptySet()), applyLive = true) }
                    }, enabled = !isLoading)
                }
            }

            SuSFSTab.KSTAT_CONFIG -> KstatTab(
                kstatConfigs = config.kstatConfigs,
                addKstatPaths = config.addKstatPaths,
                isLoading = isLoading,
                onAddPath = {
                    pathDlgWarning = null
                    pathDlgState = Triple(context.getString(R.string.add_kstat_path_title), "") { p ->
                        persist(config.copy(addKstatPaths = config.addKstatPaths + p), applyLive = true)
                    }
                },
                onAddStatic = { kstatStaticEdit = true to null },
                onEditStatic = { kstatStaticEdit = true to it },
                onRemoveStatic = { persist(config.copy(kstatConfigs = config.kstatConfigs - it), applyLive = true) },
                onUpdatePath = { p ->
                    scope.launch {
                        isLoading = true
                        val ok = SuSFSBackend.updateKstat(p)
                        isLoading = false
                        toast(if (ok) "Updated" else context.getString(R.string.susfs_command_failed))
                    }
                },
                onRemovePath = { persist(config.copy(addKstatPaths = config.addKstatPaths - it), applyLive = true) },
                onReset = {
                    resetDlgState = Triple(
                        context.getString(R.string.reset_kstat_config_title),
                        context.getString(R.string.reset_kstat_config_message),
                    ) { persist(config.copy(kstatConfigs = emptySet(), addKstatPaths = emptySet()), applyLive = true) }
                },
            )

            SuSFSTab.PRIORITY_UID_FILTER -> UidFilterTab(
                title = stringResource(R.string.susfs_priority_uid_filter),
                description = stringResource(R.string.susfs_priority_uid_filter_description),
                warning = stringResource(R.string.susfs_priority_uid_filter_warning),
                appsHeader = stringResource(R.string.susfs_priority_uid_filter_apps),
                emptyMessage = stringResource(R.string.susfs_priority_uid_filter_empty),
                selectLabel = stringResource(R.string.susfs_priority_uid_filter_select),
                clearLabel = stringResource(R.string.susfs_priority_uid_filter_clear),
                icon = Icons.Default.Security,
                packages = config.priorityUidFilter,
                apps = apps,
                isLoading = isLoading,
                onSelectApps = {
                    appPickerState = Triple(context.getString(R.string.susfs_priority_uid_filter_select), config.priorityUidFilter) { sel ->
                        config = config.copy(priorityUidFilter = sel)
                    }
                },
                onApply = { persist(config, applyLive = true) },
                onClear = { persist(config.copy(priorityUidFilter = emptySet()), applyLive = true) },
            )

            SuSFSTab.ENABLED_FEATURES -> EnabledFeaturesTab(
                runtime = runtime,
                enableLog = config.enableLog,
                onToggleLog = { persist(config.copy(enableLog = it), applyLive = true) },
            )
        }
    }

    // ---- 1:1 SukiSU-Nova Top-Level Chrome (Miuix vs Material 3) ----
    if (uiMode == UiMode.Miuix) {
        val scrollBehavior = MiuixScrollBehavior()
        MiuixScaffold(
            topBar = {
                MiuixTopAppBar(
                    title = stringResource(R.string.extension_susfs_title),
                    actions = {
                        MiuixIconButton(onClick = onToggleUiMode) {
                            MiuixIcon(Icons.Default.Palette, contentDescription = stringResource(R.string.ui_mode_material))
                        }
                        MiuixIconButton(onClick = { reloadAll() }) {
                            MiuixIcon(Icons.Default.Refresh, contentDescription = stringResource(R.string.refresh))
                        }
                    },
                    scrollBehavior = scrollBehavior,
                )
            }
        ) { innerPadding ->
            LazyColumn(
                modifier = Modifier
                    .fillMaxSize()
                    .scrollEndHaptic()
                    .overScrollVertical()
                    .nestedScroll(scrollBehavior.nestedScrollConnection)
                    .padding(horizontal = 16.dp),
                contentPadding = innerPadding,
            ) {
                item {
                    NativeCard(modifier = Modifier.padding(vertical = 8.dp)) {
                        OverlayDropdownPreference(
                            title = stringResource(R.string.susfs_config_title),
                            items = tabLabels,
                            selectedIndex = selectedTab.ordinal,
                            onSelectedIndexChange = { selectedTab = SuSFSTab.entries[it] },
                        )
                    }
                    Box(modifier = Modifier.fillMaxWidth().height(4.dp)) {
                        if (isLoading) MiuixProgress(modifier = Modifier.fillMaxWidth())
                    }
                    Column(verticalArrangement = Arrangement.spacedBy(12.dp), content = tabBody)
                    Spacer(Modifier.height(28.dp))
                }
            }
        }
    } else {
        val scrollBehavior = TopAppBarDefaults.exitUntilCollapsedScrollBehavior()
        M3Scaffold(
            modifier = Modifier.nestedScroll(scrollBehavior.nestedScrollConnection),
            topBar = {
                LargeTopAppBar(
                    title = { M3Text(stringResource(R.string.extension_susfs_title)) },
                    actions = {
                        M3IconButton(onClick = onToggleUiMode) {
                            M3Icon(Icons.Default.Palette, contentDescription = stringResource(R.string.ui_mode_miuix))
                        }
                        M3IconButton(onClick = { reloadAll() }) {
                            M3Icon(Icons.Default.Refresh, contentDescription = stringResource(R.string.refresh))
                        }
                    },
                    scrollBehavior = scrollBehavior,
                )
            }
        ) { innerPadding ->
            LazyColumn(
                modifier = Modifier.fillMaxSize().padding(horizontal = 16.dp),
                contentPadding = innerPadding,
            ) {
                item {
                    NativeCard(modifier = Modifier.padding(vertical = 8.dp)) {
                        M3DropdownRow(
                            title = stringResource(R.string.susfs_config_title),
                            selectedLabel = tabLabels[selectedTab.ordinal],
                            items = tabLabels,
                            selectedIndex = selectedTab.ordinal,
                            onSelected = { selectedTab = SuSFSTab.entries[it] },
                        )
                    }
                    Box(modifier = Modifier.fillMaxWidth().height(4.dp)) {
                        if (isLoading) M3Progress(modifier = Modifier.fillMaxWidth())
                    }
                    Column(verticalArrangement = Arrangement.spacedBy(12.dp), content = tabBody)
                    Spacer(Modifier.height(28.dp))
                }
            }
        }
    }
}
