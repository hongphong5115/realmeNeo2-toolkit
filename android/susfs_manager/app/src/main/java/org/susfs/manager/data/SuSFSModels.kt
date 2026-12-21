package org.susfs.manager.data

import android.graphics.drawable.Drawable
import androidx.annotation.StringRes
import org.susfs.manager.R

enum class UiMode {
    Miuix,
    Material,
}

enum class SuSFSTab(@StringRes val displayNameRes: Int) {
    BASIC_SETTINGS(R.string.susfs_tab_basic_settings),
    FEATURE_TOGGLES(R.string.susfs_tab_feature_toggles),
    SUS_PATHS(R.string.susfs_tab_sus_paths),
    SUS_PATH_UID_FILTER(R.string.susfs_sus_path_uid_filter),
    SUS_LOOP_PATHS(R.string.susfs_tab_sus_loop_paths),
    SUS_MAPS(R.string.susfs_tab_sus_maps),
    KSTAT_CONFIG(R.string.susfs_tab_kstat_config),
    PRIORITY_UID_FILTER(R.string.susfs_priority_uid_filter),
    ENABLED_FEATURES(R.string.susfs_tab_enabled_features),
}

data class SuSFSRuntimeInfo(
    val loaded: Boolean = false,
    val version: String = "Unknown",
    val variant: String = "Unknown",
    val implementation: String = "KPM",
    val activeSlot: String = "",
    val kernelRelease: String = "",
    val kernelVersion: String = "",
    val deviceInfo: String = "",
    val enabledFeatures: Set<String> = emptySet(),
)

data class EnabledFeature(
    val name: String,
    val isEnabled: Boolean,
    val canConfigure: Boolean = false,
)

data class AppEntry(
    val packageName: String,
    val appName: String,
    val uid: Int,
    val isSystemApp: Boolean,
    val icon: Drawable?,
)

data class BackupPreview(
    val version: String,
    val timestamp: Long,
    val deviceInfo: String,
    val isFsusBinary: Boolean = false,
)

data class SuSFSConfigModel(
    val unameValue: String = "default",
    val buildTimeValue: String = "default",
    val executeInPostFsData: Boolean = false,
    val autoStartEnabled: Boolean = false,
    val enableLog: Boolean = false,
    val hideSusMountsForAllProcs: Boolean = true,
    val enableHideBl: Boolean = false,
    val enableCleanupResidue: Boolean = false,
    val enableAvcLogSpoofing: Boolean = false,
    val apatchUidMode: String = "non_su",
    val cmdlineOrBootconfigPath: String = "",
    val susPaths: Set<String> = emptySet(),
    val susLoopPaths: Set<String> = emptySet(),
    val susMaps: Set<String> = emptySet(),
    val kstatConfigs: Set<String> = emptySet(),
    val addKstatPaths: Set<String> = emptySet(),
    val priorityUidFilter: Set<String> = emptySet(),
    val susPathUidFilter: Set<String> = emptySet(),
) {
    fun hasAutoStartConfig(): Boolean =
        (unameValue.isNotBlank() && unameValue != "default") ||
            (buildTimeValue.isNotBlank() && buildTimeValue != "default") ||
            susPaths.isNotEmpty() ||
            susLoopPaths.isNotEmpty() ||
            susMaps.isNotEmpty() ||
            priorityUidFilter.isNotEmpty() ||
            susPathUidFilter.isNotEmpty() ||
            kstatConfigs.isNotEmpty() ||
            addKstatPaths.isNotEmpty() ||
            cmdlineOrBootconfigPath.isNotBlank()
}

val ALL_SUSFS_FEATURES = listOf(
    "CONFIG_KSU_SUSFS_SUS_PATH",
    "CONFIG_KSU_SUSFS_SUS_MOUNT",
    "CONFIG_KSU_SUSFS_SUS_KSTAT",
    "CONFIG_KSU_SUSFS_SPOOF_UNAME",
    "CONFIG_KSU_SUSFS_ENABLE_LOG",
    "CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS",
    "CONFIG_KSU_SUSFS_SPOOF_CMDLINE_OR_BOOTCONFIG",
    "CONFIG_KSU_SUSFS_OPEN_REDIRECT",
    "CONFIG_KSU_SUSFS_SUS_MAP",
    "CONFIG_KSU_SUSFS_PRIORITY_UID_FILTER",
)
