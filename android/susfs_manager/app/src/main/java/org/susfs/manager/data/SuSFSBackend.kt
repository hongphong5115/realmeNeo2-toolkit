package org.susfs.manager.data

import android.content.Context
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.util.Base64
import com.topjohnwu.superuser.Shell
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

object SuSFSBackend {
    private const val CTL_BIN = "/data/adb/ap/bin/susfs_ctl"
    private const val CTL_FALLBACK = "/data/adb/modules/susfs4ksu/bin/susfs_ctl"
    private const val CTL_UPDATE_FALLBACK = "/data/adb/modules_update/susfs4ksu/bin/susfs_ctl"

    private fun ctlCmd(): String =
        "CTL=$CTL_BIN; [ -x \"\$CTL\" ] || CTL=$CTL_FALLBACK; [ -x \"\$CTL\" ] || CTL=$CTL_UPDATE_FALLBACK; \"\$CTL\""

    private fun shQuote(s: String): String = "'" + s.replace("'", "'\\''") + "'"

    suspend fun hasRoot(): Boolean = withContext(Dispatchers.IO) {
        runCatching { Shell.getShell().isRoot }.getOrDefault(false)
    }

    private fun runRoot(cmd: String): Pair<Boolean, String> {
        val res = Shell.cmd(cmd).exec()
        val out = res.out.joinToString("\n").trim()
        return res.isSuccess to out
    }

    suspend fun loadStatus(): SuSFSRuntimeInfo = withContext(Dispatchers.IO) {
        val (ok, out) = runRoot("${ctlCmd()} status")
        if (!ok || !out.startsWith("{")) return@withContext SuSFSRuntimeInfo()
        runCatching {
            val o = JSONObject(out)
            val feats = mutableSetOf<String>()
            val arr = o.optJSONArray("enabledFeatures")
            if (arr != null) {
                for (i in 0 until arr.length()) feats.add(arr.getString(i))
            }
            SuSFSRuntimeInfo(
                loaded = o.optBoolean("loaded", false),
                selinuxHideLoaded = o.optBoolean("selinuxHideLoaded", false),
                version = o.optString("version", "Unknown"),
                variant = o.optString("variant", "Unknown"),
                implementation = o.optString("implementation", "KPM"),
                activeSlot = o.optString("activeSlot", ""),
                kernelRelease = o.optString("kernelRelease", ""),
                kernelVersion = o.optString("kernelVersion", ""),
                deviceInfo = o.optString("deviceInfo", ""),
                enabledFeatures = feats,
            )
        }.getOrDefault(SuSFSRuntimeInfo())
    }

    suspend fun loadConfig(): SuSFSConfigModel = withContext(Dispatchers.IO) {
        val (ok, out) = runRoot("${ctlCmd()} config-get")
        if (!ok || !out.startsWith("{")) return@withContext SuSFSConfigModel()
        parseConfigJson(out) ?: SuSFSConfigModel()
    }

    fun parseConfigJson(jsonText: String): SuSFSConfigModel? = runCatching {
        val root = JSONObject(jsonText)
        val o = root.optJSONObject("configurations") ?: root
        fun strSet(key: String, sep: String): Set<String> {
            val raw = o.opt(key) ?: return emptySet()
            return when (raw) {
                is JSONArray -> (0 until raw.length()).mapNotNull { raw.optString(it).takeIf { s -> s.isNotBlank() } }.toSet()
                is String -> raw.split(sep).map { it.trim() }.filter { it.isNotBlank() }.toSet()
                else -> emptySet()
            }
        }
        SuSFSConfigModel(
            unameValue = o.optString("uname_value", "default").ifBlank { "default" },
            buildTimeValue = o.optString("build_time_value", "default").ifBlank { "default" },
            executeInPostFsData = o.optBoolean("execute_in_post_fs_data", false),
            autoStartEnabled = o.optBoolean("auto_start_enabled", false),
            enableLog = o.optBoolean("enable_log", false),
            hideSusMountsForAllProcs = o.optBoolean("hide_sus_mounts_for_all_procs", true),
            enableHideBl = o.optBoolean("enable_hide_bl", false),
            enableCleanupResidue = o.optBoolean("enable_cleanup_residue", false),
            enableAvcLogSpoofing = o.optBoolean("enable_avc_log_spoofing", false),
            enableSelinuxHide = o.optBoolean("enable_selinux_hide", false),
            apatchUidMode = o.optString("apatch_uid_mode", "non_su").ifBlank { "non_su" },
            cmdlineOrBootconfigPath = o.optString("cmdline_or_bootconfig_path", ""),
            susPaths = strSet("sus_paths", ";"),
            susLoopPaths = strSet("sus_loop_paths", ";"),
            susMaps = strSet("sus_maps", ";"),
            kstatConfigs = strSet("kstat_configs", ";;"),
            addKstatPaths = strSet("add_kstat_paths", ";"),
            priorityUidFilter = strSet("priority_uid_filter", ","),
            susPathUidFilter = strSet("sus_path_uid_filter", ","),
        )
    }.getOrNull()

    fun configToJson(c: SuSFSConfigModel): JSONObject = JSONObject().apply {
        put("uname_value", c.unameValue.ifBlank { "default" })
        put("build_time_value", c.buildTimeValue.ifBlank { "default" })
        put("execute_in_post_fs_data", c.executeInPostFsData)
        put("auto_start_enabled", c.autoStartEnabled)
        put("enable_log", c.enableLog)
        put("hide_sus_mounts_for_all_procs", c.hideSusMountsForAllProcs)
        put("enable_hide_bl", c.enableHideBl)
        put("enable_cleanup_residue", c.enableCleanupResidue)
        put("enable_avc_log_spoofing", c.enableAvcLogSpoofing)
        put("enable_selinux_hide", c.enableSelinuxHide)
        put("apatch_uid_mode", c.apatchUidMode.ifBlank { "non_su" })
        put("cmdline_or_bootconfig_path", c.cmdlineOrBootconfigPath)
        put("sus_paths", JSONArray(c.susPaths.sorted()))
        put("sus_loop_paths", JSONArray(c.susLoopPaths.sorted()))
        put("sus_maps", JSONArray(c.susMaps.sorted()))
        put("kstat_configs", JSONArray(c.kstatConfigs.sorted()))
        put("add_kstat_paths", JSONArray(c.addKstatPaths.sorted()))
        put("priority_uid_filter", JSONArray(c.priorityUidFilter.sorted()))
        put("sus_path_uid_filter", JSONArray(c.susPathUidFilter.sorted()))
    }

    private fun configToEnv(c: SuSFSConfigModel): String = buildString {
        appendLine("uname_value=${c.unameValue.ifBlank { "default" }}")
        appendLine("build_time_value=${c.buildTimeValue.ifBlank { "default" }}")
        appendLine("execute_in_post_fs_data=${c.executeInPostFsData}")
        appendLine("auto_start_enabled=${c.autoStartEnabled}")
        appendLine("enable_log=${c.enableLog}")
        appendLine("hide_sus_mounts_for_all_procs=${c.hideSusMountsForAllProcs}")
        appendLine("enable_hide_bl=${c.enableHideBl}")
        appendLine("enable_cleanup_residue=${c.enableCleanupResidue}")
        appendLine("enable_avc_log_spoofing=${c.enableAvcLogSpoofing}")
        appendLine("enable_selinux_hide=${c.enableSelinuxHide}")
        appendLine("apatch_uid_mode=${c.apatchUidMode.ifBlank { "non_su" }}")
        appendLine("cmdline_or_bootconfig_path=${c.cmdlineOrBootconfigPath}")
        appendLine("sus_paths=${c.susPaths.sorted().joinToString(";")}")
        appendLine("sus_loop_paths=${c.susLoopPaths.sorted().joinToString(";")}")
        appendLine("sus_maps=${c.susMaps.sorted().joinToString(";")}")
        appendLine("kstat_configs=${c.kstatConfigs.sorted().joinToString(";;")}")
        appendLine("add_kstat_paths=${c.addKstatPaths.sorted().joinToString(";")}")
        appendLine("priority_uid_filter=${c.priorityUidFilter.sorted().joinToString(",")}")
        appendLine("sus_path_uid_filter=${c.susPathUidFilter.sorted().joinToString(",")}")
    }

    suspend fun saveConfig(config: SuSFSConfigModel, applyLive: Boolean): Boolean = withContext(Dispatchers.IO) {
        val jsonStr = configToJson(config).toString(2) + "\n"
        val envStr = configToEnv(config)
        val b64Json = Base64.encodeToString(jsonStr.toByteArray(Charsets.UTF_8), Base64.NO_WRAP)
        val b64Env = Base64.encodeToString(envStr.toByteArray(Charsets.UTF_8), Base64.NO_WRAP)
        val (ok1, _) = runRoot("${ctlCmd()} save-config ${shQuote(b64Json)} ${shQuote(b64Env)}")
        if (!ok1) return@withContext false
        if (applyLive) {
            val (ok2, _) = runRoot("${ctlCmd()} apply")
            return@withContext ok2
        }
        true
    }

    suspend fun updateKstat(path: String): Boolean = withContext(Dispatchers.IO) {
        runRoot("${ctlCmd()} kstat-update ${shQuote(path)}").first
    }

    suspend fun updateKstatFullClone(path: String): Boolean = withContext(Dispatchers.IO) {
        runRoot("${ctlCmd()} kstat-update-full-clone ${shQuote(path)}").first
    }

    suspend fun setSelinuxHide(enabled: Boolean): Boolean = withContext(Dispatchers.IO) {
        runRoot("${ctlCmd()} selinux-hide ${if (enabled) "1" else "0"}").first
    }

    suspend fun resetAll(): Boolean = withContext(Dispatchers.IO) {
        runRoot("${ctlCmd()} reset").first
    }

    suspend fun installCmdlineFromUri(context: Context, uri: Uri): String? = withContext(Dispatchers.IO) {
        val bytes = context.contentResolver.openInputStream(uri)?.use { it.readBytes() } ?: return@withContext null
        val target = "/data/adb/susfs_manager/cmdline_spoof.txt"
        val b64 = Base64.encodeToString(bytes, Base64.NO_WRAP)
        val (ok, _) = runRoot("${ctlCmd()} backup-write ${shQuote(target)} ${shQuote(b64)}")
        if (ok) target else null
    }

    suspend fun exportBackupToUri(context: Context, uri: Uri, config: SuSFSConfigModel, version: String): Boolean =
        withContext(Dispatchers.IO) {
            runCatching {
                val conf = configToJson(config).apply {
                    put("priority_uid_filter", config.priorityUidFilter.sorted().joinToString(","))
                    put("sus_path_uid_filter", config.susPathUidFilter.sorted().joinToString(","))
                }
                val wrapper = JSONObject().apply {
                    put("version", version)
                    put("timestamp", System.currentTimeMillis())
                    put("deviceInfo", "${Build.MANUFACTURER} ${Build.MODEL} (${Build.VERSION.RELEASE})")
                    put("configurations", conf)
                }
                context.contentResolver.openOutputStream(uri)?.use { out ->
                    out.write((wrapper.toString(2) + "\n").toByteArray(Charsets.UTF_8))
                } ?: return@runCatching false
                true
            }.getOrDefault(false)
        }

    suspend fun inspectBackupUri(context: Context, uri: Uri): Pair<BackupPreview, ByteArray>? =
        withContext(Dispatchers.IO) {
            val bytes = context.contentResolver.openInputStream(uri)?.use { it.readBytes() } ?: return@withContext null
            if (bytes.size >= 4 && bytes[0] == 'F'.code.toByte() && bytes[1] == 'S'.code.toByte() &&
                bytes[2] == 'U'.code.toByte() && bytes[3] == 'S'.code.toByte()
            ) {
                return@withContext BackupPreview(
                    version = "FSUS v1",
                    timestamp = System.currentTimeMillis(),
                    deviceInfo = "SukiSU-Nova binary config",
                    isFsusBinary = true,
                ) to bytes
            }
            val text = bytes.toString(Charsets.UTF_8)
            val obj = runCatching { JSONObject(text) }.getOrNull() ?: return@withContext null
            if (parseConfigJson(text) == null) return@withContext null
            val preview = BackupPreview(
                version = obj.optString("version", "v2.4.0"),
                timestamp = obj.optLong("timestamp", System.currentTimeMillis()),
                deviceInfo = obj.optString("deviceInfo", "Unknown"),
                isFsusBinary = false,
            )
            preview to bytes
        }

    suspend fun restoreFromBytes(preview: BackupPreview, bytes: ByteArray): Boolean = withContext(Dispatchers.IO) {
        if (preview.isFsusBinary) {
            val tmp = "/data/adb/susfs_manager/backups/import_fsus.tmp"
            val b64 = Base64.encodeToString(bytes, Base64.NO_WRAP)
            val (wOk, _) = runRoot("${ctlCmd()} backup-write ${shQuote(tmp)} ${shQuote(b64)}")
            if (!wOk) return@withContext false
            val (iOk, _) = runRoot("${ctlCmd()} import-fsus ${shQuote(tmp)} && rm -f ${shQuote(tmp)}")
            if (!iOk) return@withContext false
            runRoot("${ctlCmd()} apply")
            return@withContext true
        }
        val parsed = parseConfigJson(bytes.toString(Charsets.UTF_8)) ?: return@withContext false
        saveConfig(parsed, applyLive = true)
    }

    suspend fun loadInstalledApps(context: Context): List<AppEntry> = withContext(Dispatchers.IO) {
        val pm = context.packageManager
        val pkgs = runCatching {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                pm.getInstalledApplications(PackageManager.ApplicationInfoFlags.of(0))
            } else {
                @Suppress("DEPRECATION")
                pm.getInstalledApplications(0)
            }
        }.getOrDefault(emptyList())

        pkgs.filter { it.uid in 10000..19999 }
            .map { ai ->
                val isSys = (ai.flags and ApplicationInfo.FLAG_SYSTEM) != 0
                val label = runCatching { pm.getApplicationLabel(ai).toString() }.getOrDefault(ai.packageName)
                val icon = runCatching { pm.getApplicationIcon(ai) }.getOrNull()
                AppEntry(
                    packageName = ai.packageName,
                    appName = label,
                    uid = ai.uid,
                    isSystemApp = isSys,
                    icon = icon,
                )
            }
            .sortedWith(compareBy<AppEntry> { it.isSystemApp }.thenBy { it.appName.lowercase() })
    }
}
