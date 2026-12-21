package org.susfs.manager.ui

import android.graphics.drawable.Drawable
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Delete
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.Info
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch as M3Switch
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.Icon as M3Icon
import androidx.compose.material3.IconButton as M3IconButton
import androidx.compose.material3.Button as M3Button
import androidx.compose.material3.FilledTonalButton as M3TonalButton
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.graphics.drawable.toBitmap
import org.susfs.manager.R
import org.susfs.manager.data.UiMode
import org.susfs.manager.ui.theme.LocalUiMode
import top.yukonga.miuix.kmp.basic.ButtonDefaults as MiuixButtonDefaults
import top.yukonga.miuix.kmp.basic.Card as MiuixCard
import top.yukonga.miuix.kmp.basic.Icon as MiuixIcon
import top.yukonga.miuix.kmp.basic.IconButton as MiuixIconButton
import top.yukonga.miuix.kmp.basic.Text as MiuixText
import top.yukonga.miuix.kmp.basic.TextButton as MiuixTextButton
import top.yukonga.miuix.kmp.theme.MiuixTheme

@Composable
fun NativeCard(
    modifier: Modifier = Modifier,
    content: @Composable ColumnScope.() -> Unit,
) {
    if (LocalUiMode.current == UiMode.Miuix) {
        MiuixCard(modifier = modifier.fillMaxWidth()) {
            Column(modifier = Modifier.fillMaxWidth(), content = content)
        }
    } else {
        Surface(
            modifier = modifier.fillMaxWidth(),
            shape = RoundedCornerShape(22.dp),
            color = MaterialTheme.colorScheme.surfaceContainerLow,
            contentColor = MaterialTheme.colorScheme.onSurface,
        ) {
            Column(modifier = Modifier.fillMaxWidth(), content = content)
        }
    }
}

@Composable
fun SegmentedM3Column(
    items: List<@Composable () -> Unit>,
    modifier: Modifier = Modifier,
) {
    Column(modifier = modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(2.dp)) {
        items.forEachIndexed { idx, item ->
            val top = if (idx == 0) 20.dp else 4.dp
            val bottom = if (idx == items.lastIndex) 20.dp else 4.dp
            Surface(
                modifier = Modifier.fillMaxWidth(),
                shape = RoundedCornerShape(topStart = top, topEnd = top, bottomStart = bottom, bottomEnd = bottom),
                color = MaterialTheme.colorScheme.surfaceContainerLow,
                contentColor = MaterialTheme.colorScheme.onSurface,
            ) {
                item()
            }
        }
    }
}

@Composable
fun M3SwitchRow(
    title: String,
    summary: String,
    checked: Boolean,
    enabled: Boolean,
    onCheckedChange: (Boolean) -> Unit,
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(enabled = enabled) { onCheckedChange(!checked) }
            .padding(horizontal = 16.dp, vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            M3Text(title, style = MaterialTheme.typography.titleMedium)
            if (summary.isNotEmpty()) {
                M3Text(
                    summary,
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
        M3Switch(checked = checked, onCheckedChange = onCheckedChange, enabled = enabled)
    }
}

@Composable
fun M3DropdownRow(
    title: String,
    selectedLabel: String,
    items: List<String>,
    selectedIndex: Int,
    onSelected: (Int) -> Unit,
    enabled: Boolean = true,
) {
    var expanded by remember { mutableStateOf(false) }
    Box {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .clickable(enabled = enabled) { expanded = true }
                .padding(horizontal = 16.dp, vertical = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            M3Text(title, style = MaterialTheme.typography.titleMedium)
            M3Text(
                selectedLabel,
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.primary,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
        }
        DropdownMenu(expanded = expanded, onDismissRequest = { expanded = false }) {
            items.forEachIndexed { idx, label ->
                DropdownMenuItem(
                    text = {
                        M3Text(
                            label,
                            fontWeight = if (idx == selectedIndex) FontWeight.SemiBold else FontWeight.Normal,
                            color = if (idx == selectedIndex) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface,
                        )
                    },
                    onClick = {
                        expanded = false
                        onSelected(idx)
                    }
                )
            }
        }
    }
}

@Composable
fun DescriptionCard(
    title: String,
    description: String,
    warning: String? = null,
) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    NativeCard {
        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (miuix) {
                    MiuixIcon(Icons.Default.Info, contentDescription = null, tint = MiuixTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                    MiuixText(title, style = MiuixTheme.textStyles.title4, fontWeight = FontWeight.Medium)
                } else {
                    M3Icon(Icons.Default.Info, contentDescription = null, tint = MaterialTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                    M3Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium)
                }
            }
            if (miuix) {
                MiuixText(description, style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            } else {
                M3Text(description, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            if (!warning.isNullOrBlank()) {
                val warnBg = if (miuix) Color(0x20FF9F0A) else MaterialTheme.colorScheme.errorContainer.copy(alpha = 0.45f)
                val warnFg = if (miuix) Color(0xFFFFB340) else MaterialTheme.colorScheme.onErrorContainer
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(10.dp))
                        .background(warnBg)
                        .padding(10.dp)
                ) {
                    if (miuix) {
                        MiuixText(warning, style = MiuixTheme.textStyles.body2, color = warnFg)
                    } else {
                        M3Text(warning, style = MaterialTheme.typography.bodySmall, color = warnFg)
                    }
                }
            }
        }
    }
}

@Composable
fun SectionHeader(title: String, icon: ImageVector, count: Int) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 4.dp, vertical = 2.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            if (miuix) {
                MiuixIcon(icon, contentDescription = null, tint = MiuixTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                MiuixText(title, style = MiuixTheme.textStyles.body1, fontWeight = FontWeight.Medium)
            } else {
                M3Icon(icon, contentDescription = null, tint = MaterialTheme.colorScheme.primary, modifier = Modifier.size(18.dp))
                M3Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium)
            }
        }
        Box(
            modifier = Modifier
                .clip(RoundedCornerShape(999.dp))
                .background(if (miuix) MiuixTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.primaryContainer)
                .padding(horizontal = 10.dp, vertical = 2.dp)
        ) {
            if (miuix) {
                MiuixText(count.toString(), style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onPrimaryContainer)
            } else {
                M3Text(count.toString(), style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onPrimaryContainer)
            }
        }
    }
}

@Composable
fun EmptyStateCard(message: String) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    NativeCard {
        Box(modifier = Modifier.fillMaxWidth().padding(28.dp), contentAlignment = Alignment.Center) {
            if (miuix) {
                MiuixText(message, style = MiuixTheme.textStyles.body2, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
            } else {
                M3Text(message, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

@Composable
fun PathItemCard(
    path: String,
    icon: ImageVector,
    isLoading: Boolean,
    onEdit: (() -> Unit)? = null,
    onDelete: () -> Unit,
    subtitle: String? = null,
) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    NativeCard {
        Row(
            modifier = Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            if (miuix) {
                MiuixIcon(icon, contentDescription = null, tint = MiuixTheme.colorScheme.onSurfaceVariantSummary, modifier = Modifier.size(20.dp))
            } else {
                M3Icon(icon, contentDescription = null, tint = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.size(20.dp))
            }
            Column(modifier = Modifier.weight(1f)) {
                if (miuix) {
                    MiuixText(path, style = MiuixTheme.textStyles.body2)
                    if (!subtitle.isNullOrBlank()) {
                        MiuixText(subtitle, fontSize = 12.sp, color = MiuixTheme.colorScheme.onSurfaceVariantSummary)
                    }
                } else {
                    M3Text(path, style = MaterialTheme.typography.bodyMedium)
                    if (!subtitle.isNullOrBlank()) {
                        M3Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
            }
            if (onEdit != null) {
                if (miuix) {
                    MiuixIconButton(onClick = onEdit, enabled = !isLoading) {
                        MiuixIcon(Icons.Default.Edit, contentDescription = stringResource(R.string.edit), modifier = Modifier.size(18.dp))
                    }
                } else {
                    M3IconButton(onClick = onEdit, enabled = !isLoading) {
                        M3Icon(Icons.Default.Edit, contentDescription = stringResource(R.string.edit), modifier = Modifier.size(18.dp))
                    }
                }
            }
            if (miuix) {
                MiuixIconButton(onClick = onDelete, enabled = !isLoading) {
                    MiuixIcon(Icons.Default.Delete, contentDescription = stringResource(R.string.delete), tint = MiuixTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                }
            } else {
                M3IconButton(onClick = onDelete, enabled = !isLoading) {
                    M3Icon(Icons.Default.Delete, contentDescription = stringResource(R.string.delete), tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                }
            }
        }
    }
}

@Composable
fun AppDrawableIcon(drawable: Drawable?, modifier: Modifier = Modifier) {
    val bmp = remember(drawable) {
        runCatching { drawable?.toBitmap(96, 96)?.asImageBitmap() }.getOrNull()
    }
    if (bmp != null) {
        Image(
            bitmap = bmp,
            contentDescription = null,
            modifier = modifier.clip(RoundedCornerShape(10.dp)),
        )
    } else {
        Box(
            modifier = modifier
                .clip(RoundedCornerShape(10.dp))
                .background(Color(0xFF2C2C2E))
        )
    }
}

@Composable
fun BottomActionButtons(
    primaryText: String,
    onPrimary: () -> Unit,
    secondaryText: String? = null,
    onSecondary: (() -> Unit)? = null,
    isLoading: Boolean = false,
    enabled: Boolean = true,
) {
    val miuix = LocalUiMode.current == UiMode.Miuix
    Column(modifier = Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        if (miuix) {
            MiuixTextButton(
                text = primaryText,
                onClick = onPrimary,
                enabled = !isLoading && enabled,
                modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
                colors = MiuixButtonDefaults.textButtonColorsPrimary(),
            )
            if (secondaryText != null && onSecondary != null) {
                MiuixTextButton(
                    text = secondaryText,
                    onClick = onSecondary,
                    enabled = !isLoading && enabled,
                    modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
                )
            }
        } else {
            M3Button(
                onClick = onPrimary,
                enabled = !isLoading && enabled,
                modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
            ) { M3Text(primaryText) }
            if (secondaryText != null && onSecondary != null) {
                M3TonalButton(
                    onClick = onSecondary,
                    enabled = !isLoading && enabled,
                    modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
                ) { M3Text(secondaryText) }
            }
        }
    }
}

@Composable
fun ResetActionButton(title: String, onClick: () -> Unit, enabled: Boolean = true) {
    if (LocalUiMode.current == UiMode.Miuix) {
        MiuixTextButton(
            text = title,
            onClick = onClick,
            enabled = enabled,
            modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
        )
    } else {
        M3TonalButton(
            onClick = onClick,
            enabled = enabled,
            modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp),
        ) { M3Text(title, color = MaterialTheme.colorScheme.error) }
    }
}
