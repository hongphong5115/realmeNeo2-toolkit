package org.susfs.manager.ui

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.state.ToggleableState
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import org.susfs.manager.R
import org.susfs.manager.data.AppEntry
import org.susfs.manager.data.BackupPreview
import org.susfs.manager.data.SuSFSRuntimeInfo
import org.susfs.manager.ui.theme.rememberControlledTextFieldState
import top.yukonga.miuix.kmp.basic.Button
import top.yukonga.miuix.kmp.basic.ButtonDefaults
import top.yukonga.miuix.kmp.basic.Checkbox
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.basic.TextButton
import top.yukonga.miuix.kmp.basic.TextField
import top.yukonga.miuix.kmp.preference.SwitchPreference
import top.yukonga.miuix.kmp.theme.MiuixTheme
import top.yukonga.miuix.kmp.window.WindowDialog
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable
fun MiuixDialogBox(
    show: Boolean,
    title: String,
    onDismiss: () -> Unit,
    confirmText: String,
    onConfirm: () -> Unit,
    confirmEnabled: Boolean = true,
    body: @Composable ColumnScope.() -> Unit,
) {
    if (!show) return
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
                    TextButton(
                        text = stringResource(R.string.cancel),
                        onClick = onDismiss,
                        modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                    )
                    TextButton(
                        text = confirmText,
                        onClick = onConfirm,
                        enabled = confirmEnabled,
                        modifier = Modifier.weight(1f).heightIn(min = 48.dp),
                        colors = ButtonDefaults.textButtonColorsPrimary(),
                    )
                }
            }
        }
    )
}

@Composable
fun LabeledTextField(
    value: String,
    onValueChange: (String) -> Unit,
    label: String,
    enabled: Boolean = true,
    showHeaderLabel: Boolean = false,
    modifier: Modifier = Modifier,
) {
    val state = rememberControlledTextFieldState(value, onValueChange)
    Column(modifier = modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(6.dp)) {
        if (showHeaderLabel) {
            Text(
                text = label,
                style = MiuixTheme.textStyles.footnote1,
                color = MiuixTheme.colorScheme.onSurfaceVariantSummary,
                modifier = Modifier.padding(horizontal = 4.dp),
            )
        }
        TextField(
            state = state,
            label = label,
            useLabelAsPlaceholder = true,
            enabled = enabled,
            modifier = Modifier.fillMaxWidth(),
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
    MiuixDialogBox(
        show = show,
        title = title,
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.susfs_save),
        confirmEnabled = text.trim().startsWith("/"),
        onConfirm = { onSave(text.trim()) },
    ) {
        if (!warning.isNullOrBlank()) {
            Text(warning, style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        }
        LabeledTextField(value = text, onValueChange = { text = it }, label = label)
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

    val filtered = remember(apps, query, showSys, selected) {
        val q = query.trim().lowercase()
        apps.filter { a ->
            (showSys || !a.isSystemApp || a.packageName in selected) &&
                (q.isEmpty() || a.appName.lowercase().contains(q) || a.packageName.lowercase().contains(q) || a.uid.toString().contains(q))
        }
    }

    MiuixDialogBox(
        show = true,
        title = title,
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.confirm),
        onConfirm = { onConfirm(selected) },
    ) {
        LabeledTextField(value = query, onValueChange = { query = it }, label = stringResource(R.string.search))
        SwitchPreference(
            title = stringResource(R.string.show_system_apps),
            checked = showSys,
            onCheckedChange = { showSys = it },
        )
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
                        Text(app.appName, style = MiuixTheme.textStyles.body2, fontWeight = FontWeight.Medium)
                        Text("${app.packageName} (${app.uid})", style = MiuixTheme.textStyles.footnote1, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    }
                    Checkbox(
                        state = ToggleableState(isChecked),
                        onClick = {
                            selected = if (isChecked) selected - app.packageName else selected + app.packageName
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

    MiuixDialogBox(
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
            LabeledTextField(path, { path = it }, stringResource(R.string.susfs_path_label), showHeaderLabel = true)
            Text(stringResource(R.string.kstat_section_identity), fontWeight = FontWeight.SemiBold)
            LabeledTextField(ino, { ino = it }, "spoofed_ino", showHeaderLabel = true)
            LabeledTextField(dev, { dev = it }, "spoofed_dev", showHeaderLabel = true)
            LabeledTextField(nlink, { nlink = it }, "spoofed_nlink", showHeaderLabel = true)
            Text(stringResource(R.string.kstat_section_storage), fontWeight = FontWeight.SemiBold)
            LabeledTextField(size, { size = it }, "spoofed_size", showHeaderLabel = true)
            LabeledTextField(blocks, { blocks = it }, "spoofed_blocks", showHeaderLabel = true)
            LabeledTextField(blksize, { blksize = it }, "spoofed_blksize", showHeaderLabel = true)
            Text(stringResource(R.string.kstat_section_timestamps), fontWeight = FontWeight.SemiBold)
            LabeledTextField(aSec, { aSec = it }, "atime_tv_sec", showHeaderLabel = true)
            LabeledTextField(aNsec, { aNsec = it }, "atime_tv_nsec", showHeaderLabel = true)
            LabeledTextField(mSec, { mSec = it }, "mtime_tv_sec", showHeaderLabel = true)
            LabeledTextField(mNsec, { mNsec = it }, "mtime_tv_nsec", showHeaderLabel = true)
            LabeledTextField(cSec, { cSec = it }, "ctime_tv_sec", showHeaderLabel = true)
            LabeledTextField(cNsec, { cNsec = it }, "ctime_tv_nsec", showHeaderLabel = true)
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
    MiuixDialogBox(
        show = show,
        title = stringResource(R.string.susfs_slot_info_title),
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.confirm),
        onConfirm = onDismiss,
    ) {
        Text(stringResource(R.string.susfs_slot_draft_hint), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
        AppCard {
            Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text("Slot: ${runtime.activeSlot.ifBlank { "active" }}", fontWeight = FontWeight.Medium)
                Text("${stringResource(R.string.susfs_uname_label)}: ${runtime.kernelRelease}", style = MiuixTheme.textStyles.body2)
                Text("${stringResource(R.string.susfs_build_time_label)}: ${runtime.kernelVersion}", style = MiuixTheme.textStyles.body2)
                Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Button(
                        onClick = { onUseUname(runtime.kernelRelease); onDismiss() },
                        enabled = runtime.kernelRelease.isNotBlank(),
                        modifier = Modifier.weight(1f),
                    ) { Text(stringResource(R.string.susfs_slot_use_uname)) }
                    Button(
                        onClick = { onUseBuildTime(runtime.kernelVersion); onDismiss() },
                        enabled = runtime.kernelVersion.isNotBlank(),
                        modifier = Modifier.weight(1f),
                    ) { Text(stringResource(R.string.susfs_slot_use_build_time)) }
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
    MiuixDialogBox(
        show = true,
        title = stringResource(R.string.susfs_restore_confirm_title),
        onDismiss = onDismiss,
        confirmText = stringResource(R.string.susfs_restore_confirm),
        onConfirm = onConfirm,
    ) {
        Text(stringResource(R.string.susfs_restore_confirm_description), style = MiuixTheme.textStyles.body2)
        AppCard {
            Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text(stringResource(R.string.susfs_backup_info_date, df.format(Date(preview.timestamp))), style = MiuixTheme.textStyles.body2)
                Text(stringResource(R.string.susfs_backup_info_device, preview.deviceInfo), style = MiuixTheme.textStyles.body2)
                Text(stringResource(R.string.susfs_backup_info_version, preview.version), style = MiuixTheme.textStyles.body2)
            }
        }
    }
}
