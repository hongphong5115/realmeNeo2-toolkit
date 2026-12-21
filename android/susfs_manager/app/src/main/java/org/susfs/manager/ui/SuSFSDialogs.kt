package org.susfs.manager.ui

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TextButton as M3TextButton
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import org.susfs.manager.R
import org.susfs.manager.data.AppEntry
import org.susfs.manager.data.BackupPreview
import org.susfs.manager.data.SuSFSRuntimeInfo
import org.susfs.manager.data.UiMode
import org.susfs.manager.ui.theme.LocalUiMode
import org.susfs.manager.ui.theme.rememberControlledTextFieldState
import top.yukonga.miuix.kmp.basic.Button as MiuixButton
import top.yukonga.miuix.kmp.basic.ButtonDefaults as MiuixButtonDefaults
import top.yukonga.miuix.kmp.basic.Text as MiuixText
import top.yukonga.miuix.kmp.basic.TextButton as MiuixTextButton
import top.yukonga.miuix.kmp.basic.TextField as MiuixTextField
import top.yukonga.miuix.kmp.preference.SwitchPreference
import top.yukonga.miuix.kmp.theme.MiuixTheme
import top.yukonga.miuix.kmp.window.WindowDialog
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable
fun NativeDialog(
    show: Boolean,
    title: String,
    onDismiss: () -> Unit,
    confirmText: String,
    onConfirm: () -> Unit,
    confirmEnabled: Boolean = true,
    body: @Composable ColumnScope.() -> Unit,
) {
    if (!show) return
    if (LocalUiMode.current == UiMode.Miuix) {
        WindowDialog(
            show = true,
            title = title,
            onDismissRequest = onDismiss,
            content = {
                Column(
                    modifier = Modifier.fillMaxWidth().padding(horizontal = 4.dp),
                    verticalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    body()
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(12.dp),
                    ) {
                        MiuixTextButton(
                            text = stringResource(R.string.cancel),
                            onClick = onDismiss,
                            modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                        )
                        MiuixTextButton(
                            text = confirmText,
                            onClick = onConfirm,
                            enabled = confirmEnabled,
                            modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                            colors = MiuixButtonDefaults.textButtonColorsPrimary(),
                        )
                    }
                }
            }
        )
    } else {
        AlertDialog(
            onDismissRequest = onDismiss,
            title = { M3Text(title) },
            text = {
                Column(modifier = Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(10.dp), content = body)
            },
            dismissButton = {
                M3TextButton(onClick = onDismiss) { M3Text(stringResource(R.string.cancel)) }
            },
            confirmButton = {
                M3TextButton(onClick = onConfirm, enabled = confirmEnabled) { M3Text(confirmText) }
            }
        )
    }
}

@Composable
fun NativeTextField(
    value: String,
    onValueChange: (String) -> Unit,
    label: String,
    enabled: Boolean = true,
    modifier: Modifier = Modifier,
) {
    if (LocalUiMode.current == UiMode.Miuix) {
        val state = rememberControlledTextFieldState(value, onValueChange)
        MiuixTextField(
            state = state,
            label = label,
            useLabelAsPlaceholder = true,
            enabled = enabled,
            modifier = modifier.fillMaxWidth(),
        )
    } else {
        OutlinedTextField(
            value = value,
            onValueChange = onValueChange,
            label = { M3Text(label) },
            enabled = enabled,
            singleLine = true,
            modifier = modifier.fillMaxWidth(),
        )
    }
}

@Composable
fun PathInputDialog(
    show: Boolean,
    title: String,
    label: String,
    initialValue: String,
    warning: String? = null,
    onDismiss: () -> Unit,
    onSave: (String) -> Unit,
) {
    var text by remember(show, initialValue) { mutableStateOf(initialValue) }
    NativeDialog(
        show = show,
        title = title,
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.susfs_save),
        confirmEnabled = text.trim().startsWith("/"),
        onConfirm = { onSave(text.trim()) },
    ) {
        if (!warning.isNullOrBlank()) {
            MiuixText(warning, style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        }
        NativeTextField(value = text, onValueChange = { text = it }, label = label)
    }
}

@Composable
fun AppMultiSelectDialog(
    show: Boolean,
    title: String,
    apps: List<AppEntry>,
    initialSelected: Set<String>,
    onDismiss: () -> Unit,
    onConfirm: (Set<String>) -> Unit,
) {
    if (!show) return
    var query by remember(show) { mutableStateOf("") }
    var showSys by remember(show) { mutableStateOf(false) }
    var selected by remember(show, initialSelected) { mutableStateOf(initialSelected) }
    val miuix = LocalUiMode.current == UiMode.Miuix

    val filtered = remember(apps, query, showSys, selected) {
        val q = query.trim().lowercase()
        apps.filter { a ->
            (showSys || !a.isSystemApp || a.packageName in selected) &&
                (q.isEmpty() || a.appName.lowercase().contains(q) || a.packageName.lowercase().contains(q) || a.uid.toString().contains(q))
        }
    }

    NativeDialog(
        show = true,
        title = title,
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.confirm),
        onConfirm = { onConfirm(selected) },
    ) {
        NativeTextField(value = query, onValueChange = { query = it }, label = stringResource(R.string.search))
        if (miuix) {
            SwitchPreference(
                title = stringResource(R.string.show_system_apps),
                checked = showSys,
                onCheckedChange = { showSys = it },
            )
        } else {
            M3SwitchRow(
                title = stringResource(R.string.show_system_apps),
                summary = "",
                checked = showSys,
                enabled = true,
                onCheckedChange = { showSys = it },
            )
        }
        LazyColumn(
            modifier = Modifier.fillMaxWidth().heightIn(max = 340.dp),
            verticalArrangement = Arrangement.spacedBy(4.dp),
        ) {
            items(filtered, key = { it.packageName }) { app ->
                val isChecked = app.packageName in selected
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clickable {
                            selected = if (isChecked) selected - app.packageName else selected + app.packageName
                        }
                        .padding(vertical = 6.dp, horizontal = 4.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    AppDrawableIcon(app.icon, modifier = Modifier.size(36.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        if (miuix) {
                            MiuixText(app.appName, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                            MiuixText("${app.packageName} (${app.uid})", style = MiuixTheme.textStyles.footnote1, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                        } else {
                            M3Text(app.appName, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                            M3Text("${app.packageName} (${app.uid})", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                    Checkbox(
                        checked = isChecked,
                        onCheckedChange = {
                            selected = if (it) selected + app.packageName else selected - app.packageName
                        }
                    )
                }
            }
        }
    }
}

@Composable
fun KstatStaticDialog(
    show: Boolean,
    initialLine: String?,
    onDismiss: () -> Unit,
    onSave: (String) -> Unit,
) {
    if (!show) return
    val p = remember(show, initialLine) { (initialLine ?: "||||||||||||").split("|") }
    var path by remember(show, initialLine) { mutableStateOf(p.getOrElse(0) { "" }) }
    var ino by remember(show, initialLine) { mutableStateOf(p.getOrElse(1) { "default" }) }
    var dev by remember(show, initialLine) { mutableStateOf(p.getOrElse(2) { "default" }) }
    var nlink by remember(show, initialLine) { mutableStateOf(p.getOrElse(3) { "default" }) }
    var size by remember(show, initialLine) { mutableStateOf(p.getOrElse(4) { "default" }) }
    var aSec by remember(show, initialLine) { mutableStateOf(p.getOrElse(5) { "default" }) }
    var aNsec by remember(show, initialLine) { mutableStateOf(p.getOrElse(6) { "default" }) }
    var mSec by remember(show, initialLine) { mutableStateOf(p.getOrElse(7) { "default" }) }
    var mNsec by remember(show, initialLine) { mutableStateOf(p.getOrElse(8) { "default" }) }
    var cSec by remember(show, initialLine) { mutableStateOf(p.getOrElse(9) { "default" }) }
    var cNsec by remember(show, initialLine) { mutableStateOf(p.getOrElse(10) { "default" }) }
    var blocks by remember(show, initialLine) { mutableStateOf(p.getOrElse(11) { "default" }) }
    var blksize by remember(show, initialLine) { mutableStateOf(p.getOrElse(12) { "default" }) }

    NativeDialog(
        show = true,
        title = stringResource(if (initialLine == null) R.string.add_kstat_statically_title else R.string.edit_kstat_statically_title),
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.susfs_save),
        confirmEnabled = path.trim().startsWith("/"),
        onConfirm = {
            val fields = listOf(path.trim(), ino, dev, nlink, size, aSec, aNsec, mSec, mNsec, cSec, cNsec, blocks, blksize)
                .mapIndexed { idx, v -> if (idx == 0) v else v.trim().ifBlank { "default" } }
            onSave(fields.joinToString("|"))
        }
    ) {
        Column(
            modifier = Modifier.fillMaxWidth().heightIn(max = 380.dp).verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            NativeTextField(path, { path = it }, stringResource(R.string.susfs_path_label))
            MiuixText(stringResource(R.string.kstat_section_identity), fontWeight = FontWeight.SemiBold)
            NativeTextField(ino, { ino = it }, "spoofed_ino")
            NativeTextField(dev, { dev = it }, "spoofed_dev")
            NativeTextField(nlink, { nlink = it }, "spoofed_nlink")
            MiuixText(stringResource(R.string.kstat_section_storage), fontWeight = FontWeight.SemiBold)
            NativeTextField(size, { size = it }, "spoofed_size")
            NativeTextField(blocks, { blocks = it }, "spoofed_blocks")
            NativeTextField(blksize, { blksize = it }, "spoofed_blksize")
            MiuixText(stringResource(R.string.kstat_section_timestamps), fontWeight = FontWeight.SemiBold)
            NativeTextField(aSec, { aSec = it }, "atime_tv_sec")
            NativeTextField(aNsec, { aNsec = it }, "atime_tv_nsec")
            NativeTextField(mSec, { mSec = it }, "mtime_tv_sec")
            NativeTextField(mNsec, { mNsec = it }, "mtime_tv_nsec")
            NativeTextField(cSec, { cSec = it }, "ctime_tv_sec")
            NativeTextField(cNsec, { cNsec = it }, "ctime_tv_nsec")
        }
    }
}

@Composable
fun SlotInfoDialog(
    show: Boolean,
    runtime: SuSFSRuntimeInfo,
    onDismiss: () -> Unit,
    onUseUname: (String) -> Unit,
    onUseBuildTime: (String) -> Unit,
) {
    NativeDialog(
        show = show,
        title = stringResource(R.string.susfs_slot_info_title),
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.confirm),
        onConfirm = onDismiss,
    ) {
        MiuixText(stringResource(R.string.susfs_slot_draft_hint), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        NativeCard {
            Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                MiuixText("Slot: ${runtime.activeSlot.ifBlank { "active" }}", fontWeight = FontWeight.Medium)
                MiuixText("${stringResource(R.string.susfs_uname_label)}: ${runtime.kernelRelease}", style = MiuixTheme.textStyles.body2)
                MiuixText("${stringResource(R.string.susfs_build_time_label)}: ${runtime.kernelVersion}", style = MiuixTheme.textStyles.body2)
                Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    MiuixButton(
                        onClick = { onUseUname(runtime.kernelRelease); onDismiss() },
                        enabled = runtime.kernelRelease.isNotBlank(),
                        modifier = Modifier.weight(1f),
                    ) { MiuixText(stringResource(R.string.susfs_slot_use_uname)) }
                    MiuixButton(
                        onClick = { onUseBuildTime(runtime.kernelVersion); onDismiss() },
                        enabled = runtime.kernelVersion.isNotBlank(),
                        modifier = Modifier.weight(1f),
                    ) { MiuixText(stringResource(R.string.susfs_slot_use_build_time)) }
                }
            }
        }
    }
}

@Composable
fun RestoreConfirmDialog(
    preview: BackupPreview?,
    onDismiss: () -> Unit,
    onConfirm: () -> Unit,
) {
    if (preview == null) return
    val df = remember { SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.getDefault()) }
    NativeDialog(
        show = true,
        title = stringResource(R.string.susfs_restore_confirm_title),
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.susfs_restore_confirm),
        onConfirm = onConfirm,
    ) {
        MiuixText(stringResource(R.string.susfs_restore_confirm_description), style = MiuixTheme.textStyles.body2)
        NativeCard {
            Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                MiuixText(stringResource(R.string.susfs_backup_info_date, df.format(Date(preview.timestamp))), style = MiuixTheme.textStyles.body2)
                MiuixText(stringResource(R.string.susfs_backup_info_device, preview.deviceInfo), style = MiuixTheme.textStyles.body2)
                MiuixText(stringResource(R.string.susfs_backup_info_version, preview.version), style = MiuixTheme.textStyles.body2)
            }
        }
    }
}
