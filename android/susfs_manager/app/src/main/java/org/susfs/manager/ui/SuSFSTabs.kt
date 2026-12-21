package org.susfs.manager.ui

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.susfs.manager.R
import org.susfs.manager.data.*
import top.yukonga.miuix.kmp.basic.Button
import top.yukonga.miuix.kmp.basic.Icon
import top.yukonga.miuix.kmp.basic.IconButton
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.basic.TextButton
import top.yukonga.miuix.kmp.preference.OverlayDropdownPreference
import top.yukonga.miuix.kmp.preference.SwitchPreference
import top.yukonga.miuix.kmp.theme.MiuixTheme
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable
fun BasicSettingsTab(
    config: SuSFSConfigModel,
    isLoading: Boolean,
    onUnameDraft: (String) -> Unit,
    onBuildTimeDraft: (String) -> Unit,
    onExecLocationChange: (Boolean) -> Unit,
    onApplyBasic: () -> Unit,
    onShowSlotInfo: () -> Unit,
    onPickCmdlineUri: (android.net.Uri) -> Unit,
    onClearCmdline: () -> Unit,
    onBackupToUri: (android.net.Uri) -> Unit,
    onRestorePickUri: (android.net.Uri) -> Unit,
    onResetAll: () -> Unit,
) {
    val locItems = listOf(
        stringResource(R.string.susfs_execution_location_service),
        stringResource(R.string.susfs_execution_location_post_fs_data),
    )

    val cmdlineLauncher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let(onPickCmdlineUri) }
    val backupLauncher = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri -> uri?.let(onBackupToUri) }
    val restoreLauncher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let(onRestorePickUri) }

    var showBackupDlg by remember { mutableStateOf(false) }
    var showRestoreDlg by remember { mutableStateOf(false) }

    MiuixDialogBox(
        show = showBackupDlg,
        title = stringResource(R.string.susfs_backup_title),
        onDismiss = { showBackupDlg = false },
        confirmText = stringResource(R.string.susfs_backup_create),
        onConfirm = {
            showBackupDlg = false
            val ts = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.getDefault()).format(Date())
            backupLauncher.launch("SuSFS_Config_$ts.susfs_backup")
        }
    ) {
        Text(stringResource(R.string.susfs_backup_description), style = MiuixTheme.textStyles.body2)
    }

    MiuixDialogBox(
        show = showRestoreDlg,
        title = stringResource(R.string.susfs_restore_title),
        onDismiss = { showRestoreDlg = false },
        confirmText = stringResource(R.string.susfs_restore_select_file),
        onConfirm = {
            showRestoreDlg = false
            restoreLauncher.launch(arrayOf("application/json", "application/octet-stream", "*/*"))
        }
    ) {
        Text(stringResource(R.string.susfs_restore_description), style = MiuixTheme.textStyles.body2)
    }

    DescriptionCard(
        title = stringResource(R.string.susfs_config_description),
        description = stringResource(R.string.susfs_config_description_text),
    )

    LabeledTextField(
        value = config.unameValue,
        onValueChange = onUnameDraft,
        label = stringResource(R.string.susfs_uname_label),
        enabled = !isLoading,
        showHeaderLabel = true,
    )

    LabeledTextField(
        value = config.buildTimeValue,
        onValueChange = onBuildTimeDraft,
        label = stringResource(R.string.susfs_build_time_label),
        enabled = !isLoading,
        showHeaderLabel = true,
    )

    AppCard {
        OverlayDropdownPreference(
            title = stringResource(R.string.susfs_execution_location_label),
            summary = if (config.executeInPostFsData) locItems[1] else locItems[0],
            items = locItems,
            selectedIndex = if (config.executeInPostFsData) 1 else 0,
            onSelectedIndexChange = { onExecLocationChange(it == 1) },
            enabled = !isLoading,
        )
    }

    BottomActionButtons(
        primaryText = stringResource(R.string.susfs_apply),
        onPrimary = onApplyBasic,
        isLoading = isLoading,
        enabled = config.unameValue.isNotBlank() || config.buildTimeValue.isNotBlank(),
    )

    AppCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Icon(Icons.Default.Info, null, tint = MiuixTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                Text(stringResource(R.string.susfs_slot_info_title), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium)
            }
            Text(stringResource(R.string.susfs_slot_info_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            Button(onClick = onShowSlotInfo, enabled = !isLoading, modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp)) {
                Text(stringResource(R.string.susfs_slot_info_title))
            }
        }
    }

    AppCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(stringResource(R.string.susfs_cmdline_or_bootconfig_title), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium, color = MiuixTheme.colorScheme.primary)
            Text(stringResource(R.string.susfs_cmdline_or_bootconfig_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            val currentPath = config.cmdlineOrBootconfigPath.ifBlank { stringResource(R.string.susfs_cmdline_or_bootconfig_none) }
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(MiuixTheme.colorScheme.surfaceVariant.copy(alpha = 0.35f))
                    .padding(10.dp)
            ) {
                Text(stringResource(R.string.susfs_cmdline_or_bootconfig_current, currentPath), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            }
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(
                    onClick = { cmdlineLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*")) },
                    enabled = !isLoading,
                    modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                ) { Text(stringResource(R.string.susfs_cmdline_or_bootconfig_pick_file)) }
                if (config.cmdlineOrBootconfigPath.isNotBlank()) {
                    IconButton(onClick = onClearCmdline, enabled = !isLoading) {
                        Icon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error)
                    }
                }
            }
        }
    }

    AppCard {
        Row(modifier = Modifier.fillMaxWidth().padding(12.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Button(onClick = { showBackupDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                Text(stringResource(R.string.susfs_backup_title))
            }
            Button(onClick = { showRestoreDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                Text(stringResource(R.string.susfs_restore_title))
            }
        }
    }

    ResetActionButton(
        title = stringResource(R.string.susfs_reset_confirm_title),
        onClick = onResetAll,
        enabled = !isLoading,
    )
}

@Composable
fun FeatureTogglesTab(
    config: SuSFSConfigModel,
    runtime: SuSFSRuntimeInfo,
    isLoading: Boolean,
    onUpdate: (SuSFSConfigModel, Boolean) -> Unit,
    onToggleSelinuxHide: (Boolean) -> Unit,
) {
    val canAuto = config.hasAutoStartConfig()

    AppCard {
        Box(modifier = Modifier.padding(14.dp)) {
            Text(stringResource(R.string.config_status_explanation), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        }
    }

    AppCard {
        SwitchPreference(
            title = stringResource(R.string.susfs_enable_log_label),
            summary = stringResource(R.string.susfs_log_config_description),
            checked = config.enableLog,
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(enableLog = it), true) },
        )
        SwitchPreference(
            title = stringResource(R.string.susfs_autostart_title),
            summary = stringResource(if (canAuto) R.string.susfs_autostart_description else R.string.susfs_autostart_requirement),
            checked = config.autoStartEnabled,
            enabled = !isLoading && (canAuto || config.autoStartEnabled),
            onCheckedChange = { onUpdate(config.copy(autoStartEnabled = it), false) },
        )
        SwitchPreference(
            title = stringResource(R.string.hide_bl_script),
            summary = stringResource(R.string.hide_bl_script_description),
            checked = config.enableHideBl,
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(enableHideBl = it), false) },
        )
        SwitchPreference(
            title = stringResource(R.string.cleanup_residue),
            summary = stringResource(R.string.cleanup_residue_description),
            checked = config.enableCleanupResidue,
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(enableCleanupResidue = it), false) },
        )
        SwitchPreference(
            title = stringResource(R.string.avc_log_spoofing),
            summary = stringResource(R.string.avc_log_spoofing_description),
            checked = config.enableAvcLogSpoofing,
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(enableAvcLogSpoofing = it), true) },
        )
        SwitchPreference(
            title = stringResource(R.string.susfs_hide_mounts_for_all_procs_label),
            summary = stringResource(if (config.hideSusMountsForAllProcs) R.string.susfs_hide_mounts_for_all_procs_enabled_description else R.string.susfs_hide_mounts_for_all_procs_disabled_description),
            checked = config.hideSusMountsForAllProcs,
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(hideSusMountsForAllProcs = it), true) },
        )
        SwitchPreference(
            title = stringResource(R.string.hide_selinux_modifications),
            summary = stringResource(if (runtime.selinuxHideLoaded) R.string.hide_selinux_modifications_description else R.string.hide_selinux_kpm_missing),
            checked = config.enableSelinuxHide,
            enabled = !isLoading,
            onCheckedChange = onToggleSelinuxHide,
        )
        SwitchPreference(
            title = stringResource(R.string.apatch_uid_mode_label),
            summary = stringResource(if (config.apatchUidMode == "exclude") R.string.apatch_uid_mode_exclude else R.string.apatch_uid_mode_non_su),
            checked = config.apatchUidMode == "exclude",
            enabled = !isLoading,
            onCheckedChange = { onUpdate(config.copy(apatchUidMode = if (it) "exclude" else "non_su"), true) },
        )
    }
}

@Composable
fun SusPathsTab(
    paths: Set<String>,
    apps: List<AppEntry>,
    isLoading: Boolean,
    onAddPath: () -> Unit,
    onAddAppPath: () -> Unit,
    onEditPath: (String) -> Unit,
    onRemovePaths: (Collection<String>) -> Unit,
    onReset: () -> Unit,
) {
    val appByPkg = remember(apps) { apps.associateBy { it.packageName } }
    val (appGroups, otherPaths) = remember(paths) {
        val re = Regex(".*/Android/(?:data|obb)/([^/]+)/?.*")
        val map = mutableMapOf<String, MutableList<String>>()
        val others = mutableListOf<String>()
        paths.forEach { p ->
            val m = re.find(p)
            if (m != null) map.getOrPut(m.groupValues[1]) { mutableListOf() }.add(p)
            else others.add(p)
        }
        map.toList().sortedBy { it.first } to others.sorted()
    }

    if (appGroups.isNotEmpty()) {
        SectionHeader(stringResource(R.string.app_paths_section), Icons.Default.Apps, appGroups.size)
        appGroups.forEach { (pkg, list) ->
            val info = appByPkg[pkg]
            AppCard {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    AppDrawableIcon(info?.icon, modifier = Modifier.size(36.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        Text(info?.appName ?: pkg, fontWeight = FontWeight.Medium)
                        Text(list.sorted().joinToString("\n"), fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    }
                    IconButton(onClick = { onRemovePaths(list) }, enabled = !isLoading) {
                        Icon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                    }
                }
            }
        }
    }

    if (otherPaths.isNotEmpty()) {
        SectionHeader(stringResource(R.string.other_paths_section), Icons.Default.Folder, otherPaths.size)
        otherPaths.forEach { p ->
            PathItemCard(
                path = p,
                icon = Icons.Default.Folder,
                isLoading = isLoading,
                onEdit = { onEditPath(p) },
                onDelete = { onRemovePaths(listOf(p)) },
            )
        }
    }

    if (paths.isEmpty()) {
        EmptyStateCard(stringResource(R.string.susfs_no_paths_configured))
    }

    BottomActionButtons(
        primaryText = stringResource(R.string.add_custom_path),
        onPrimary = onAddPath,
        secondaryText = stringResource(R.string.susfs_add_app_path),
        onSecondary = onAddAppPath,
        isLoading = isLoading,
    )

    if (paths.isNotEmpty()) {
        ResetActionButton(stringResource(R.string.susfs_reset_paths_title), onReset, enabled = !isLoading)
    }
}

@Composable
fun UidFilterTab(
    title: String,
    description: String,
    warning: String,
    appsHeader: String,
    emptyMessage: String,
    selectLabel: String,
    clearLabel: String,
    icon: ImageVector,
    packages: Set<String>,
    apps: List<AppEntry>,
    isLoading: Boolean,
    onSelectApps: () -> Unit,
    onApply: () -> Unit,
    onClear: () -> Unit,
) {
    val appByPkg = remember(apps) { apps.associateBy { it.packageName } }

    DescriptionCard(title, description, warning)
    SectionHeader(appsHeader, icon, packages.size)

    if (packages.isEmpty()) {
        EmptyStateCard(emptyMessage)
    } else {
        packages.sorted().forEach { pkg ->
            val info = appByPkg[pkg]
            AppCard {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    AppDrawableIcon(info?.icon, modifier = Modifier.size(32.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        Text(info?.appName ?: pkg, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                        Text(pkg, fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    }
                }
            }
        }
    }

    BottomActionButtons(
        primaryText = selectLabel,
        onPrimary = onSelectApps,
        secondaryText = stringResource(R.string.confirm),
        onSecondary = onApply,
        isLoading = isLoading,
    )
    if (packages.isNotEmpty()) {
        ResetActionButton(clearLabel, onClear, enabled = !isLoading)
    }
}

@Composable
fun KstatTab(
    kstatConfigs: Set<String>,
    addKstatPaths: Set<String>,
    isLoading: Boolean,
    onAddPath: () -> Unit,
    onAddStatic: () -> Unit,
    onEditStatic: (String) -> Unit,
    onRemoveStatic: (String) -> Unit,
    onUpdatePath: (String) -> Unit,
    onUpdateFullClonePath: (String) -> Unit,
    onRemovePath: (String) -> Unit,
    onReset: () -> Unit,
) {
    DescriptionCard(
        title = stringResource(R.string.kstat_config_description_title),
        description = listOf(
            stringResource(R.string.kstat_config_description_add_statically),
            stringResource(R.string.kstat_config_description_add),
            stringResource(R.string.kstat_config_description_update),
            stringResource(R.string.kstat_config_description_update_full_clone),
        ).joinToString("\n"),
    )

    if (kstatConfigs.isNotEmpty()) {
        SectionHeader(stringResource(R.string.static_kstat_config), Icons.Default.Settings, kstatConfigs.size)
        kstatConfigs.sorted().forEach { line ->
            val p = line.split("|")
            PathItemCard(
                path = p.getOrElse(0) { line },
                subtitle = "ino=${p.getOrElse(1) { "default" }} · size=${p.getOrElse(4) { "default" }}",
                icon = Icons.Default.Settings,
                isLoading = isLoading,
                onEdit = { onEditStatic(line) },
                onDelete = { onRemoveStatic(line) },
            )
        }
    }

    if (addKstatPaths.isNotEmpty()) {
        SectionHeader(stringResource(R.string.kstat_path_management), Icons.Default.Folder, addKstatPaths.size)
        addKstatPaths.sorted().forEach { path ->
            AppCard {
                Column(modifier = Modifier.fillMaxWidth().padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        Icon(Icons.Default.Folder, null, tint = MiuixTheme.colorScheme.onSurfaceVariantSummary, modifier = Modifier.size(20.dp))
                        Text(path, style = MiuixTheme.textStyles.body2, modifier = Modifier.weight(1f))
                        IconButton(onClick = { onRemovePath(path) }, enabled = !isLoading) {
                            Icon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                        }
                    }
                    Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        TextButton(
                            text = stringResource(R.string.susfs_update_kstat),
                            onClick = { onUpdatePath(path) },
                            enabled = !isLoading,
                            modifier = Modifier.weight(1f).heightIn(min = 40.dp),
                        )
                        TextButton(
                            text = stringResource(R.string.susfs_update_full_clone),
                            onClick = { onUpdateFullClonePath(path) },
                            enabled = !isLoading,
                            modifier = Modifier.weight(1f).heightIn(min = 40.dp),
                        )
                    }
                }
            }
        }
    }

    if (kstatConfigs.isEmpty() && addKstatPaths.isEmpty()) {
        EmptyStateCard(stringResource(R.string.no_kstat_config_message))
    }

    BottomActionButtons(
        primaryText = stringResource(R.string.add_kstat_path_title),
        onPrimary = onAddPath,
        secondaryText = stringResource(R.string.add_kstat_statically_title),
        onSecondary = onAddStatic,
        isLoading = isLoading,
    )
    if (kstatConfigs.isNotEmpty() || addKstatPaths.isNotEmpty()) {
        ResetActionButton(stringResource(R.string.reset_kstat_config_title), onReset, enabled = !isLoading)
    }
}

@Composable
fun EnabledFeaturesTab(
    runtime: SuSFSRuntimeInfo,
    enableLog: Boolean,
    onToggleLog: (Boolean) -> Unit,
) {
    var showLogDlg by remember { mutableStateOf(false) }
    var draftLog by remember(enableLog) { mutableStateOf(enableLog) }

    MiuixDialogBox(
        show = showLogDlg,
        title = stringResource(R.string.susfs_log_config_title),
        onDismiss = { showLogDlg = false },
        confirmText = stringResource(R.string.susfs_apply),
        onConfirm = { showLogDlg = false; onToggleLog(draftLog) },
    ) {
        Text(stringResource(R.string.susfs_log_config_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        SwitchPreference(title = stringResource(R.string.susfs_enable_log_label), checked = draftLog, onCheckedChange = { draftLog = it })
    }

    val variantLabel = when (runtime.variant.trim().lowercase()) {
        "gki" -> "GKI"
        "non-gki", "nongki", "nogki" -> "Non-GKI"
        else -> runtime.variant.ifBlank { stringResource(R.string.susfs_runtime_unknown) }
    }

    AppCard {
        Column(modifier = Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text("SuSFS", style = MiuixTheme.textStyles.title3)
            listOf(
                stringResource(R.string.susfs_runtime_version) to runtime.version,
                stringResource(R.string.susfs_runtime_variant) to variantLabel,
                stringResource(R.string.susfs_runtime_implementation) to runtime.implementation,
            ).forEach { (k, v) ->
                Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                    Text(k, modifier = Modifier.weight(1f), color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    Text(v, modifier = Modifier.weight(1f))
                }
            }
        }
    }

    val enabledCount = ALL_SUSFS_FEATURES.count { it in runtime.enabledFeatures }
    AppCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Text(stringResource(R.string.susfs_tab_enabled_features), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium)
            Text(stringResource(R.string.susfs_features_summary, enabledCount, ALL_SUSFS_FEATURES.size), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        }
    }

    ALL_SUSFS_FEATURES.forEach { feat ->
        val isEnabled = feat in runtime.enabledFeatures
        val canConfig = feat == "CONFIG_KSU_SUSFS_ENABLE_LOG"
        AppCard(modifier = if (canConfig) Modifier.clickable { draftLog = enableLog; showLogDlg = true } else Modifier) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(12.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(feat, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                    if (canConfig) Text(stringResource(R.string.susfs_feature_configurable), fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                }
                Box(
                    modifier = Modifier
                        .clip(RoundedCornerShape(8.dp))
                        .background(if (isEnabled) MiuixTheme.colorScheme.primaryContainer else MiuixTheme.colorScheme.surfaceVariant)
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                ) {
                    Text(
                        text = stringResource(if (isEnabled) R.string.susfs_feature_enabled else R.string.susfs_feature_disabled),
                        style = MiuixTheme.textStyles.body2,
                        color = if (isEnabled) MiuixTheme.colorScheme.onPrimaryContainer else MiuixTheme.colorScheme.onSurfaceVariantSummary,
                    )
                }
            }
        }
    }
}
