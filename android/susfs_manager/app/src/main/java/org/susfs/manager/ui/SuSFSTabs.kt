package org.susfs.manager.ui

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.Button as M3Button
import androidx.compose.material3.FilledTonalButton as M3TonalButton
import androidx.compose.material3.Icon as M3Icon
import androidx.compose.material3.IconButton as M3IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text as M3Text
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.susfs.manager.R
import org.susfs.manager.data.*
import org.susfs.manager.ui.theme.LocalUiMode
import top.yukonga.miuix.kmp.basic.Button as MiuixButton
import top.yukonga.miuix.kmp.basic.ButtonDefaults as MiuixButtonDefaults
import top.yukonga.miuix.kmp.basic.Icon as MiuixIcon
import top.yukonga.miuix.kmp.basic.IconButton as MiuixIconButton
import top.yukonga.miuix.kmp.basic.Text as MiuixText
import top.yukonga.miuix.kmp.basic.TextButton as MiuixTextButton
import top.yukonga.miuix.kmp.preference.OverlayDropdownPreference
import top.yukonga.miuix.kmp.preference.SwitchPreference
import top.yukonga.miuix.kmp.theme.MiuixTheme
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable
fun BasicSettingsTab(
    config: SuSFSConfigModel,
    runtime: SuSFSRuntimeInfo,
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
    val miuix = LocalUiMode.current == UiMode.Miuix
    val locItems = listOf(
        stringResource(R.string.susfs_execution_location_service),
        stringResource(R.string.susfs_execution_location_post_fs_data),
    )

    val cmdlineLauncher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        uri?.let(onPickCmdlineUri)
    }
    val backupLauncher = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri ->
        uri?.let(onBackupToUri)
    }
    val restoreLauncher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        uri?.let(onRestorePickUri)
    }

    var showBackupDlg by remember { mutableStateOf(false) }
    var showRestoreDlg by remember { mutableStateOf(false) }

    NativeDialog(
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
        MiuixText(stringResource(R.string.susfs_backup_description), style = MiuixTheme.textStyles.body2)
    }

    NativeDialog(
        show = showRestoreDlg,
        title = stringResource(R.string.susfs_restore_title),
        onDismiss = { showRestoreDlg = false },
        confirmText = stringResource(R.string.susfs_restore_select_file),
        onConfirm = {
            showRestoreDlg = false
            restoreLauncher.launch(arrayOf("application/json", "application/octet-stream", "*/*"))
        }
    ) {
        MiuixText(stringResource(R.string.susfs_restore_description), style = MiuixTheme.textStyles.body2)
    }

    DescriptionCard(
        title = stringResource(R.string.susfs_config_description),
        description = stringResource(R.string.susfs_config_description_text),
    )

    NativeTextField(
        value = config.unameValue,
        onValueChange = onUnameDraft,
        label = stringResource(R.string.susfs_uname_label),
        enabled = !isLoading,
    )

    NativeTextField(
        value = config.buildTimeValue,
        onValueChange = onBuildTimeDraft,
        label = stringResource(R.string.susfs_build_time_label),
        enabled = !isLoading,
    )

    NativeCard {
        if (miuix) {
            OverlayDropdownPreference(
                title = stringResource(R.string.susfs_execution_location_label),
                summary = if (config.executeInPostFsData) locItems[1] else locItems[0],
                items = locItems,
                selectedIndex = if (config.executeInPostFsData) 1 else 0,
                onSelectedIndexChange = { onExecLocationChange(it == 1) },
                enabled = !isLoading,
            )
        } else {
            M3DropdownRow(
                title = stringResource(R.string.susfs_execution_location_label),
                selectedLabel = if (config.executeInPostFsData) locItems[1] else locItems[0],
                items = locItems,
                selectedIndex = if (config.executeInPostFsData) 1 else 0,
                onSelected = { onExecLocationChange(it == 1) },
                enabled = !isLoading,
            )
        }
    }

    BottomActionButtons(
        primaryText = stringResource(R.string.susfs_apply),
        onPrimary = onApplyBasic,
        isLoading = isLoading,
        enabled = config.unameValue.isNotBlank() || config.buildTimeValue.isNotBlank(),
    )

    NativeCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (miuix) {
                    MiuixIcon(Icons.Default.Info, null, tint = MiuixTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                    MiuixText(stringResource(R.string.susfs_slot_info_title), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium)
                } else {
                    M3Icon(Icons.Default.Info, null, tint = MaterialTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                    M3Text(stringResource(R.string.susfs_slot_info_title), style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium)
                }
            }
            if (miuix) {
                MiuixText(stringResource(R.string.susfs_slot_info_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                MiuixButton(onClick = onShowSlotInfo, enabled = !isLoading, modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp)) {
                    MiuixText(stringResource(R.string.susfs_slot_info_title))
                }
            } else {
                M3Text(stringResource(R.string.susfs_slot_info_description), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                M3TonalButton(onClick = onShowSlotInfo, enabled = !isLoading, modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp)) {
                    M3Text(stringResource(R.string.susfs_slot_info_title))
                }
            }
        }
    }

    NativeCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            if (miuix) {
                MiuixText(stringResource(R.string.susfs_cmdline_or_bootconfig_title), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium, color = MiuixTheme.colorScheme.primary)
                MiuixText(stringResource(R.string.susfs_cmdline_or_bootconfig_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            } else {
                M3Text(stringResource(R.string.susfs_cmdline_or_bootconfig_title), style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium, color = MaterialTheme.colorScheme.primary)
                M3Text(stringResource(R.string.susfs_cmdline_or_bootconfig_description), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            val currentPath = config.cmdlineOrBootconfigPath.ifBlank { stringResource(R.string.susfs_cmdline_or_bootconfig_none) }
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(if (miuix) MiuixTheme.colorScheme.surfaceVariant.copy(alpha = 0.35f) else MaterialTheme.colorScheme.surfaceContainerHigh)
                    .padding(10.dp)
            ) {
                if (miuix) {
                    MiuixText(stringResource(R.string.susfs_cmdline_or_bootconfig_current, currentPath), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                } else {
                    M3Text(stringResource(R.string.susfs_cmdline_or_bootconfig_current, currentPath), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (miuix) {
                    MiuixButton(
                        onClick = { cmdlineLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*")) },
                        enabled = !isLoading,
                        modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                    ) { MiuixText(stringResource(R.string.susfs_cmdline_or_bootconfig_pick_file)) }
                    if (config.cmdlineOrBootconfigPath.isNotBlank()) {
                        MiuixIconButton(onClick = onClearCmdline, enabled = !isLoading) {
                            MiuixIcon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error)
                        }
                    }
                } else {
                    M3TonalButton(
                        onClick = { cmdlineLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*")) },
                        enabled = !isLoading,
                        modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                    ) { M3Text(stringResource(R.string.susfs_cmdline_or_bootconfig_pick_file)) }
                    if (config.cmdlineOrBootconfigPath.isNotBlank()) {
                        M3IconButton(onClick = onClearCmdline, enabled = !isLoading) {
                            M3Icon(Icons.Default.Delete, null, tint = MaterialTheme.colorScheme.error)
                        }
                    }
                }
            }
        }
    }

    // 1:1 BackupRestoreComponentMiuix
    NativeCard {
        Row(
            modifier = Modifier.fillMaxWidth().padding(12.dp),
            horizontalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            if (miuix) {
                MiuixButton(onClick = { showBackupDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                    MiuixText(stringResource(R.string.susfs_backup_title))
                }
                MiuixButton(onClick = { showRestoreDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                    MiuixText(stringResource(R.string.susfs_restore_title))
                }
            } else {
                M3TonalButton(onClick = { showBackupDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                    M3Text(stringResource(R.string.susfs_backup_title))
                }
                M3TonalButton(onClick = { showRestoreDlg = true }, enabled = !isLoading, modifier = Modifier.weight(1f).heightIn(min = 48.dp)) {
                    M3Text(stringResource(R.string.susfs_restore_title))
                }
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
    isLoading: Boolean,
    onUpdate: (SuSFSConfigModel, Boolean) -> Unit,
) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    val canAuto = config.hasAutoStartConfig()

    NativeCard {
        Box(modifier = Modifier.padding(14.dp)) {
            if (miuix) {
                MiuixText(stringResource(R.string.config_status_explanation), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            } else {
                M3Text(stringResource(R.string.config_status_explanation), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }

    val rows: List<Triple<String, String, Triple<Boolean, Boolean, (Boolean) -> Unit>>> = listOf(
        Triple(
            stringResource(R.string.susfs_enable_log_label),
            stringResource(R.string.susfs_log_config_description),
            Triple(config.enableLog, !isLoading) { v -> onUpdate(config.copy(enableLog = v), true) }
        ),
        Triple(
            stringResource(R.string.susfs_autostart_title),
            stringResource(if (canAuto) R.string.susfs_autostart_description else R.string.susfs_autostart_requirement),
            Triple(config.autoStartEnabled, !isLoading && (canAuto || config.autoStartEnabled)) { v -> onUpdate(config.copy(autoStartEnabled = v), false) }
        ),
        Triple(
            stringResource(R.string.hide_bl_script),
            stringResource(R.string.hide_bl_script_description),
            Triple(config.enableHideBl, !isLoading) { v -> onUpdate(config.copy(enableHideBl = v), false) }
        ),
        Triple(
            stringResource(R.string.cleanup_residue),
            stringResource(R.string.cleanup_residue_description),
            Triple(config.enableCleanupResidue, !isLoading) { v -> onUpdate(config.copy(enableCleanupResidue = v), false) }
        ),
        Triple(
            stringResource(R.string.avc_log_spoofing),
            stringResource(R.string.avc_log_spoofing_description),
            Triple(config.enableAvcLogSpoofing, !isLoading) { v -> onUpdate(config.copy(enableAvcLogSpoofing = v), true) }
        ),
        Triple(
            stringResource(R.string.susfs_hide_mounts_for_all_procs_label),
            stringResource(if (config.hideSusMountsForAllProcs) R.string.susfs_hide_mounts_for_all_procs_enabled_description else R.string.susfs_hide_mounts_for_all_procs_disabled_description),
            Triple(config.hideSusMountsForAllProcs, !isLoading) { v -> onUpdate(config.copy(hideSusMountsForAllProcs = v), true) }
        ),
        Triple(
            stringResource(R.string.apatch_uid_mode_label),
            stringResource(if (config.apatchUidMode == "exclude") R.string.apatch_uid_mode_exclude else R.string.apatch_uid_mode_non_su),
            Triple(config.apatchUidMode == "exclude", !isLoading) { v -> onUpdate(config.copy(apatchUidMode = if (v) "exclude" else "non_su"), true) }
        ),
    )

    if (miuix) {
        NativeCard {
            rows.forEach { (title, summary, spec) ->
                SwitchPreference(
                    title = title,
                    summary = summary,
                    checked = spec.first,
                    enabled = spec.second,
                    onCheckedChange = spec.third,
                )
            }
        }
    } else {
        SegmentedM3Column(
            items = rows.map { (title, summary, spec) ->
                {
                    M3SwitchRow(
                        title = title,
                        summary = summary,
                        checked = spec.first,
                        enabled = spec.second,
                        onCheckedChange = spec.third,
                    )
                }
            }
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
    val miuix = LocalUiMode.current == UiMode.Miuix

    if (appGroups.isNotEmpty()) {
        SectionHeader(stringResource(R.string.app_paths_section), Icons.Default.Apps, appGroups.size)
        appGroups.forEach { (pkg, list) ->
            val info = appByPkg[pkg]
            NativeCard {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    AppDrawableIcon(info?.icon, modifier = Modifier.size(36.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        if (miuix) {
                            MiuixText(info?.appName ?: pkg, fontWeight = FontWeight.Medium)
                            MiuixText(list.sorted().joinToString("\n"), fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                        } else {
                            M3Text(info?.appName ?: pkg, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                            M3Text(list.sorted().joinToString("\n"), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                    if (miuix) {
                        MiuixIconButton(onClick = { onRemovePaths(list) }, enabled = !isLoading) {
                            MiuixIcon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                        }
                    } else {
                        M3IconButton(onClick = { onRemovePaths(list) }, enabled = !isLoading) {
                            M3Icon(Icons.Default.Delete, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                        }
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
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    packages: Set<String>,
    apps: List<AppEntry>,
    isLoading: Boolean,
    onSelectApps: () -> Unit,
    onApply: () -> Unit,
    onClear: () -> Unit,
) {
    val appByPkg = remember(apps) { apps.associateBy { it.packageName } }
    val miuix = LocalUiMode.current == UiMode.Miuix

    DescriptionCard(title, description, warning)
    SectionHeader(appsHeader, icon, packages.size)

    if (packages.isEmpty()) {
        EmptyStateCard(emptyMessage)
    } else {
        packages.sorted().forEach { pkg ->
            val info = appByPkg[pkg]
            NativeCard {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    AppDrawableIcon(info?.icon, modifier = Modifier.size(32.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        if (miuix) {
                            MiuixText(info?.appName ?: pkg, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                            MiuixText(pkg, fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                        } else {
                            M3Text(info?.appName ?: pkg, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                            M3Text(pkg, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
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
    onRemovePath: (String) -> Unit,
    onReset: () -> Unit,
) {
    val miuix = LocalUiMode.current == UiMode.Miuix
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
            NativeCard {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    if (miuix) MiuixIcon(Icons.Default.Folder, null, modifier = Modifier.size(20.dp))
                    else M3Icon(Icons.Default.Folder, null, modifier = Modifier.size(20.dp))
                    Box(modifier = Modifier.weight(1f)) {
                        if (miuix) MiuixText(path, style = MiuixTheme.textStyles.body2)
                        else M3Text(path, style = MaterialTheme.typography.bodyMedium)
                    }
                    if (miuix) {
                        MiuixIconButton(onClick = { onUpdatePath(path) }, enabled = !isLoading) { MiuixIcon(Icons.Default.Refresh, null, modifier = Modifier.size(18.dp)) }
                        MiuixIconButton(onClick = { onRemovePath(path) }, enabled = !isLoading) { MiuixIcon(Icons.Default.Delete, null, tint = MiuixTheme.colorScheme.error, modifier = Modifier.size(18.dp)) }
                    } else {
                        M3IconButton(onClick = { onUpdatePath(path) }, enabled = !isLoading) { M3Icon(Icons.Default.Refresh, null, modifier = Modifier.size(18.dp)) }
                        M3IconButton(onClick = { onRemovePath(path) }, enabled = !isLoading) { M3Icon(Icons.Default.Delete, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp)) }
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
    val miuix = LocalUiMode.current == UiMode.Miuix
    var showLogDlg by remember { mutableStateOf(false) }
    var draftLog by remember(enableLog) { mutableStateOf(enableLog) }

    NativeDialog(
        show = showLogDlg,
        title = stringResource(R.string.susfs_log_config_title),
        onDismiss = { showLogDlg = false },
        confirmText = stringResource(R.string.susfs_apply),
        onConfirm = { showLogDlg = false; onToggleLog(draftLog) },
    ) {
        MiuixText(stringResource(R.string.susfs_log_config_description), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        SwitchPreference(title = stringResource(R.string.susfs_enable_log_label), checked = draftLog, onCheckedChange = { draftLog = it })
    }

    val variantLabel = when (runtime.variant.trim().lowercase()) {
        "gki" -> "GKI"
        "non-gki", "nongki", "nogki" -> "Non-GKI"
        else -> runtime.variant.ifBlank { stringResource(R.string.susfs_runtime_unknown) }
    }

    // 1:1 RuntimeInfoContent
    NativeCard {
        Column(modifier = Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            if (miuix) MiuixText("SuSFS", style = MiuixTheme.textStyles.title3)
            else M3Text("SuSFS", style = MaterialTheme.typography.titleLarge)

            listOf(
                stringResource(R.string.susfs_runtime_version) to runtime.version,
                stringResource(R.string.susfs_runtime_variant) to variantLabel,
                stringResource(R.string.susfs_runtime_implementation) to runtime.implementation,
            ).forEach { (k, v) ->
                Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                    if (miuix) {
                        MiuixText(k, modifier = Modifier.weight(1f), color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                        MiuixText(v, modifier = Modifier.weight(1f))
                    } else {
                        M3Text(k, modifier = Modifier.weight(1f), color = MaterialTheme.colorScheme.onSurfaceVariant)
                        M3Text(v, modifier = Modifier.weight(1f), style = MaterialTheme.typography.bodyMedium)
                    }
                }
            }
        }
    }

    val enabledCount = ALL_SUSFS_FEATURES.count { it in runtime.enabledFeatures }
    NativeCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            if (miuix) {
                MiuixText(stringResource(R.string.susfs_tab_enabled_features), style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium)
                MiuixText(stringResource(R.string.susfs_features_summary, enabledCount, ALL_SUSFS_FEATURES.size), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            } else {
                M3Text(stringResource(R.string.susfs_tab_enabled_features), style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium)
                M3Text(stringResource(R.string.susfs_features_summary, enabledCount, ALL_SUSFS_FEATURES.size), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }

    ALL_SUSFS_FEATURES.forEach { feat ->
        val isEnabled = feat in runtime.enabledFeatures
        val canConfig = feat == "CONFIG_KSU_SUSFS_ENABLE_LOG"
        NativeCard(
            modifier = if (canConfig) Modifier.clickable { draftLog = enableLog; showLogDlg = true } else Modifier
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(12.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    if (miuix) {
                        MiuixText(feat, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                        if (canConfig) MiuixText(stringResource(R.string.susfs_feature_configurable), fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    } else {
                        M3Text(feat, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                        if (canConfig) M3Text(stringResource(R.string.susfs_feature_configurable), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
                Box(
                    modifier = Modifier
                        .clip(RoundedCornerShape(8.dp))
                        .background(
                            if (isEnabled) {
                                if (miuix) MiuixTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.primaryContainer
                            } else {
                                if (miuix) MiuixTheme.colorScheme.surfaceVariant else MaterialTheme.colorScheme.surfaceContainerHighest
                            }
                        )
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                ) {
                    val label = stringResource(if (isEnabled) R.string.susfs_feature_enabled else R.string.susfs_feature_disabled)
                    if (miuix) {
                        MiuixText(label, style = MiuixTheme.textStyles.body2, color = if (isEnabled) MiuixTheme.colorScheme.onPrimaryContainer else MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    } else {
                        M3Text(label, style = MaterialTheme.typography.labelMedium, color = if (isEnabled) MaterialTheme.colorScheme.onPrimaryContainer else MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
            }
        }
    }
}
