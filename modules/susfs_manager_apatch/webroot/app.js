/* SuSFS Manager (APatch) - 1:1 SukiSU-Nova offline WebUI */
(() => {
  const CTL = "/data/adb/modules/susfs_manager_apatch/bin/susfs_ctl";
  const TABS = [
    { id: "basic_settings", key: "susfs_tab_basic_settings" },
    { id: "feature_toggles", key: "susfs_tab_feature_toggles" },
    { id: "sus_paths", key: "susfs_tab_sus_paths" },
    { id: "sus_path_uid_filter", key: "susfs_sus_path_uid_filter" },
    { id: "sus_loop_paths", key: "susfs_tab_sus_loop_paths" },
    { id: "sus_maps", key: "susfs_tab_sus_maps" },
    { id: "kstat_config", key: "susfs_tab_kstat_config" },
    { id: "priority_uid_filter", key: "susfs_priority_uid_filter" },
    { id: "enabled_features", key: "susfs_tab_enabled_features" },
  ];

  const ALL_FEATURES = [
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
  ];

  let cbSeq = 0;
  const state = {
    theme: localStorage.getItem("susfs_theme") || "miuix",
    lang: localStorage.getItem("susfs_lang") || "en",
    tab: "basic_settings",
    busy: false,
    runtime: { loaded: false, version: "Unknown", variant: "Unknown", implementation: "APatch KPM (susfs_v240)", activeSlot: "", kernelRelease: "", kernelVersion: "", deviceInfo: "", enabledFeatures: [] },
    config: {
      uname_value: "default",
      build_time_value: "default",
      execute_in_post_fs_data: false,
      auto_start_enabled: false,
      enable_log: false,
      hide_sus_mounts_for_all_procs: true,
      enable_hide_bl: false,
      enable_cleanup_residue: false,
      enable_avc_log_spoofing: false,
      apatch_uid_mode: "non_su",
      cmdline_or_bootconfig_path: "",
      sus_paths: [],
      sus_loop_paths: [],
      sus_maps: [],
      kstat_configs: [],
      add_kstat_paths: [],
      priority_uid_filter: [],
      sus_path_uid_filter: [],
    },
    apps: null,
  };

  const t = (key, ...args) => {
    const dict = (window.SUSFS_I18N && window.SUSFS_I18N[state.lang]) || window.SUSFS_I18N.en;
    let s = dict[key] ?? window.SUSFS_I18N.en[key] ?? key;
    args.forEach((a, i) => {
      s = s.replace(`%${i + 1}$d`, String(a)).replace("%s", String(a));
    });
    return s;
  };

  const shQuote = (s) => "'" + String(s).replace(/'/g, "'\\''") + "'";
  const toBase64 = (str) => btoa(unescape(encodeURIComponent(str)));
  const fromBase64 = (b64) => decodeURIComponent(escape(atob(b64)));

  function exec(cmd) {
    return new Promise((resolve) => {
      const cb = `_susfs_cb_${Date.now()}_${cbSeq++}`;
      window[cb] = (errno, stdout, stderr) => {
        delete window[cb];
        resolve({ errno: Number(errno), stdout: stdout || "", stderr: stderr || "" });
      };
      try {
        if (typeof ksu !== "undefined" && typeof ksu.exec === "function") {
          ksu.exec(cmd, "{}", cb);
        } else {
          delete window[cb];
          resolve({ errno: 1, stdout: "", stderr: "ksu.exec unavailable (open inside APatch Manager)" });
        }
      } catch (e) {
        delete window[cb];
        resolve({ errno: 1, stdout: "", stderr: e?.message || "exec error" });
      }
    });
  }

  let toastTimer = null;
  function toast(msg) {
    if (typeof ksu !== "undefined" && typeof ksu.toast === "function") {
      try { ksu.toast(msg); } catch (_) {}
    }
    const el = document.getElementById("toast");
    el.textContent = msg;
    el.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => el.classList.remove("show"), 2600);
  }

  function setBusy(v) {
    state.busy = v;
    document.getElementById("progress-bar").classList.toggle("active", v);
  }

  function h(tag, attrs, ...children) {
    const el = document.createElement(tag);
    if (attrs) {
      for (const [k, v] of Object.entries(attrs)) {
        if (v == null || v === false) continue;
        if (k === "class") el.className = v;
        else if (k === "style" && typeof v === "object") Object.assign(el.style, v);
        else if (k.startsWith("on") && typeof v === "function") el.addEventListener(k.slice(2).toLowerCase(), v);
        else if (k === "checked" || k === "disabled" || k === "value") el[k] = v;
        else el.setAttribute(k, v);
      }
    }
    for (const c of children.flat(Infinity)) {
      if (c == null || c === false) continue;
      el.appendChild(c instanceof Node ? c : document.createTextNode(String(c)));
    }
    return el;
  }

  function hasAutoStartConfig(c) {
    return (c.uname_value && c.uname_value !== "default") ||
      (c.build_time_value && c.build_time_value !== "default") ||
      c.sus_paths.length > 0 || c.sus_loop_paths.length > 0 || c.sus_maps.length > 0 ||
      c.priority_uid_filter.length > 0 || c.sus_path_uid_filter.length > 0 ||
      c.kstat_configs.length > 0 || c.add_kstat_paths.length > 0 ||
      Boolean(c.cmdline_or_bootconfig_path);
  }

  function configToEnv(c) {
    const lines = [
      `uname_value=${c.uname_value || "default"}`,
      `build_time_value=${c.build_time_value || "default"}`,
      `execute_in_post_fs_data=${c.execute_in_post_fs_data ? "true" : "false"}`,
      `auto_start_enabled=${c.auto_start_enabled ? "true" : "false"}`,
      `enable_log=${c.enable_log ? "true" : "false"}`,
      `hide_sus_mounts_for_all_procs=${c.hide_sus_mounts_for_all_procs ? "true" : "false"}`,
      `enable_hide_bl=${c.enable_hide_bl ? "true" : "false"}`,
      `enable_cleanup_residue=${c.enable_cleanup_residue ? "true" : "false"}`,
      `enable_avc_log_spoofing=${c.enable_avc_log_spoofing ? "true" : "false"}`,
      `apatch_uid_mode=${c.apatch_uid_mode || "non_su"}`,
      `cmdline_or_bootconfig_path=${c.cmdline_or_bootconfig_path || ""}`,
      `sus_paths=${(c.sus_paths || []).join(";")}`,
      `sus_loop_paths=${(c.sus_loop_paths || []).join(";")}`,
      `sus_maps=${(c.sus_maps || []).join(";")}`,
      `kstat_configs=${(c.kstat_configs || []).join(";;")}`,
      `add_kstat_paths=${(c.add_kstat_paths || []).join(";")}`,
      `priority_uid_filter=${(c.priority_uid_filter || []).join(",")}`,
      `sus_path_uid_filter=${(c.sus_path_uid_filter || []).join(",")}`,
    ];
    return lines.join("\n") + "\n";
  }

  async function saveConfig(applyLive = true) {
    setBusy(true);
    try {
      const b64Json = toBase64(JSON.stringify(state.config, null, 2) + "\n");
      const b64Env = toBase64(configToEnv(state.config));
      const r1 = await exec(`${CTL} save-config ${shQuote(b64Json)} ${shQuote(b64Env)}`);
      if (r1.errno !== 0) { toast(t("susfs_command_failed")); return false; }
      if (applyLive && state.runtime.loaded) {
        const r2 = await exec(`${CTL} apply`);
        if (r2.errno !== 0) { toast(r2.stderr || t("susfs_command_failed")); return false; }
        toast(t("susfs_applied_ok"));
      } else {
        toast(t("susfs_saved_ok"));
      }
      return true;
    } finally {
      setBusy(false);
    }
  }

  async function loadAll() {
    setBusy(true);
    try {
      const [st, cfg] = await Promise.all([exec(`${CTL} status`), exec(`${CTL} config-get`)]);
      if (st.errno === 0 && st.stdout.trim().startsWith("{")) {
        state.runtime = Object.assign(state.runtime, JSON.parse(st.stdout));
      }
      if (cfg.errno === 0 && cfg.stdout.trim().startsWith("{")) {
        const parsed = JSON.parse(cfg.stdout);
        state.config = Object.assign(state.config, parsed);
      }
    } catch (e) {
      toast("Load error: " + e.message);
    } finally {
      setBusy(false);
      render();
    }
  }

  async function ensureAppsLoaded() {
    if (state.apps) return state.apps;
    setBusy(true);
    const res = await exec(`${CTL} list-apps`);
    setBusy(false);
    try {
      state.apps = JSON.parse(res.stdout).sort((a, b) => a.pkg.localeCompare(b.pkg));
    } catch (_) {
      state.apps = [];
    }
    return state.apps;
  }

  function openModal(contentNode) {
    const box = document.getElementById("modal-box");
    box.replaceChildren(contentNode);
    document.getElementById("modal-backdrop").classList.add("open");
  }
  function closeModal() {
    document.getElementById("modal-backdrop").classList.remove("open");
  }

  function showConfirm(title, message, onConfirm) {
    openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
      h("h3", { class: "modal-title" }, title),
      h("div", { class: "card-sub" }, message),
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-secondary", onClick: closeModal }, t("cancel")),
        h("button", { class: "btn btn-danger", onClick: async () => { closeModal(); await onConfirm(); } }, t("confirm")),
      )
    ));
  }

  function showPathDialog(title, label, initial, onSave, warning) {
    const inp = h("input", { class: "input mono", value: initial || "", placeholder: "/vendor/..." });
    openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
      h("h3", { class: "modal-title" }, title),
      warning ? h("div", { class: "banner warn" }, warning) : null,
      h("div", { class: "field" }, h("label", null, label), inp),
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-secondary", onClick: closeModal }, t("cancel")),
        h("button", {
          class: "btn btn-primary",
          onClick: async () => {
            const val = inp.value.trim();
            if (!val.startsWith("/")) { toast("Path must start with /"); return; }
            closeModal();
            await onSave(val);
          }
        }, t("susfs_save"))
      )
    ));
    setTimeout(() => inp.focus(), 50);
  }

  async function showAppPickerModal({ title, selectedSet, multi = true, onDone }) {
    const apps = await ensureAppsLoaded();
    const chosen = new Set(selectedSet || []);
    let query = "";
    let showSys = false;

    const searchInp = h("input", { class: "input", placeholder: t("search_apps") });
    const sysChk = h("input", { type: "checkbox" });
    const listEl = h("div", { class: "app-list" });

    const renderList = () => {
      listEl.replaceChildren();
      const filtered = apps.filter((a) =>
        (showSys || !a.system || chosen.has(a.pkg)) &&
        (!query || a.pkg.toLowerCase().includes(query) || String(a.uid).includes(query))
      );
      filtered.slice(0, 200).forEach((a) => {
        const chk = h("input", { type: "checkbox", checked: chosen.has(a.pkg) });
        const toggle = () => {
          if (!multi) { chosen.clear(); chosen.add(a.pkg); closeModal(); onDone(Array.from(chosen)); return; }
          if (chosen.has(a.pkg)) chosen.delete(a.pkg); else chosen.add(a.pkg);
          chk.checked = chosen.has(a.pkg);
        };
        chk.addEventListener("click", (e) => { e.stopPropagation(); if (chk.checked) chosen.add(a.pkg); else chosen.delete(a.pkg); });
        listEl.appendChild(h("div", { class: "app-row", onClick: toggle },
          multi ? chk : null,
          h("div", null,
            h("div", { class: "app-pkg" }, a.pkg),
            h("div", { class: "app-uid" }, `UID ${a.uid}${a.system ? " · system" : ""}`)
          )
        ));
      });
    };

    searchInp.addEventListener("input", () => { query = searchInp.value.trim().toLowerCase(); renderList(); });
    sysChk.addEventListener("change", () => { showSys = sysChk.checked; renderList(); });
    renderList();

    openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "10px" } },
      h("h3", { class: "modal-title" }, title),
      searchInp,
      h("label", { style: { display: "flex", alignItems: "center", gap: "8px", fontSize: "12.5px", color: "var(--text-2)" } }, sysChk, t("show_system_apps")),
      listEl,
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-secondary", onClick: closeModal }, t("cancel")),
        multi ? h("button", { class: "btn btn-primary", onClick: async () => { closeModal(); await onDone(Array.from(chosen)); } }, t("susfs_save")) : null
      )
    ));
  }

  function showKstatStaticModal(initialLine, onSave) {
    const parts = (initialLine || "||||||||||||").split("|");
    const mk = (lbl, idx, ph = "0") => {
      const inp = h("input", { class: "input mono", value: parts[idx] || "", placeholder: ph });
      return { el: h("div", { class: "field" }, h("label", null, lbl), inp), inp };
    };
    const fPath = mk(t("susfs_path_label"), 0, "/system/bin/...");
    const fIno = mk("spoofed_ino", 1, "default");
    const fDev = mk("spoofed_dev", 2, "default");
    const fNlink = mk("spoofed_nlink", 3, "default");
    const fSize = mk("spoofed_size", 4, "default");
    const fASec = mk("atime_tv_sec", 5, "default");
    const fANsec = mk("atime_tv_nsec", 6, "default");
    const fMSec = mk("mtime_tv_sec", 7, "default");
    const fMNsec = mk("mtime_tv_nsec", 8, "default");
    const fCSec = mk("ctime_tv_sec", 9, "default");
    const fCNsec = mk("ctime_tv_nsec", 10, "default");
    const fBlocks = mk("spoofed_blocks", 11, "default");
    const fBlksize = mk("spoofed_blksize", 12, "default");

    openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "10px" } },
      h("h3", { class: "modal-title" }, initialLine ? t("edit_kstat_statically_title") : t("add_kstat_statically_title")),
      fPath.el,
      h("div", { class: "section-hdr" }, t("kstat_section_identity")),
      fIno.el, fDev.el, fNlink.el,
      h("div", { class: "section-hdr" }, t("kstat_section_storage")),
      fSize.el, fBlocks.el, fBlksize.el,
      h("div", { class: "section-hdr" }, t("kstat_section_timestamps")),
      fASec.el, fANsec.el, fMSec.el, fMNsec.el, fCSec.el, fCNsec.el,
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-secondary", onClick: closeModal }, t("cancel")),
        h("button", {
          class: "btn btn-primary",
          onClick: async () => {
            const p = fPath.inp.value.trim();
            if (!p.startsWith("/")) { toast("Path must start with /"); return; }
            const vals = [fPath, fIno, fDev, fNlink, fSize, fASec, fANsec, fMSec, fMNsec, fCSec, fCNsec, fBlocks, fBlksize]
              .map((x, i) => i === 0 ? p : (x.inp.value.trim() || "default"));
            closeModal();
            await onSave(vals.join("|"));
          }
        }, t("susfs_save"))
      )
    ));
  }

  function renderSwitch(title, desc, checked, onChange, disabled = false) {
    const inp = h("input", { type: "checkbox", checked, disabled });
    inp.addEventListener("change", () => onChange(inp.checked));
    return h("div", { class: "switch-item" },
      h("div", { class: "switch-text" },
        h("div", { class: "switch-title" }, title),
        desc ? h("div", { class: "switch-desc" }, desc) : null
      ),
      h("label", { class: "toggle" }, inp, h("span", { class: "toggle-slider" }))
    );
  }

  /* ---- TAB RENDERERS ---- */

  function renderBasicSettings() {
    const rt = state.runtime;
    const c = state.config;
    const uInp = h("input", { class: "input mono", value: c.uname_value || "default", placeholder: "default" });
    const btInp = h("input", { class: "input mono", value: c.build_time_value || "default", placeholder: "default" });
    const locSel = h("select", { class: "select" },
      h("option", { value: "service" }, t("susfs_execution_location_service")),
      h("option", { value: "post_fs_data" }, t("susfs_execution_location_post_fs_data"))
    );
    locSel.value = c.execute_in_post_fs_data ? "post_fs_data" : "service";
    locSel.addEventListener("change", async () => {
      c.execute_in_post_fs_data = locSel.value === "post_fs_data";
      await saveConfig(false);
    });

    const runtimeCard = h("div", { class: "card" },
      h("div", { class: "card-title" }, "SuSFS"),
      h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_version")), h("span", { class: "kv-v" }, rt.version || t("susfs_runtime_unknown"))),
      h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_variant")), h("span", { class: "kv-v" }, rt.variant === "NON-GKI" ? "Non-GKI" : (rt.variant || t("susfs_runtime_unknown")))),
      h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_implementation")), h("span", { class: "kv-v" }, rt.implementation))
    );

    const descCard = h("div", { class: "card" },
      h("div", { class: "card-title" }, t("susfs_config_description")),
      h("p", { class: "card-sub" }, t("susfs_config_description_text"))
    );

    const editorCard = h("div", { class: "card" },
      h("div", { class: "field" }, h("label", null, t("susfs_uname_label")), uInp),
      h("div", { class: "field" }, h("label", null, t("susfs_build_time_label")), btInp),
      h("div", { class: "dropdown-row", style: { padding: "6px 0 12px" } },
        h("label", null, t("susfs_execution_location_label")), locSel
      ),
      h("div", { class: "btn-row" },
        h("button", {
          class: "btn btn-primary",
          onClick: async () => {
            c.uname_value = uInp.value.trim() || "default";
            c.build_time_value = btInp.value.trim() || "default";
            await saveConfig(true);
            render();
          }
        }, t("susfs_apply"))
      )
    );

    const slotCard = h("div", { class: "card" },
      h("div", { class: "card-title" }, t("susfs_slot_info_title")),
      h("p", { class: "card-sub", style: { marginBottom: "10px" } }, t("susfs_slot_info_description")),
      h("button", {
        class: "btn btn-secondary",
        style: { width: "100%" },
        onClick: () => {
          openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
            h("h3", { class: "modal-title" }, t("susfs_slot_info_title")),
            h("div", { class: "banner info" }, t("susfs_slot_draft_hint")),
            h("div", { class: "card" },
              h("div", { style: { display: "flex", justifyContent: "space-between", alignItems: "center", marginBottom: "8px" } },
                h("strong", null, `Slot ${rt.activeSlot || "active"}`),
                h("span", { class: "badge on" }, t("susfs_slot_current_badge"))
              ),
              h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, "Release"), h("span", { class: "kv-v mono" }, rt.kernelRelease)),
              h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, "Version"), h("span", { class: "kv-v mono" }, rt.kernelVersion)),
              h("div", { class: "btn-row", style: { marginTop: "10px" } },
                h("button", { class: "btn btn-secondary btn-sm", onClick: () => { uInp.value = rt.kernelRelease; c.uname_value = rt.kernelRelease; closeModal(); toast(t("susfs_slot_value_filled")); } }, t("susfs_slot_use_uname")),
                h("button", { class: "btn btn-secondary btn-sm", onClick: () => { btInp.value = rt.kernelVersion; c.build_time_value = rt.kernelVersion; closeModal(); toast(t("susfs_slot_value_filled")); } }, t("susfs_slot_use_build_time"))
              )
            ),
            h("button", { class: "btn btn-primary", onClick: closeModal }, t("confirm"))
          ));
        }
      }, t("susfs_slot_info_title"))
    );

    const cmdlineCard = h("div", { class: "card" },
      h("div", { class: "card-title" }, t("susfs_cmdline_or_bootconfig_title")),
      h("p", { class: "card-sub", style: { marginBottom: "8px" } }, t("susfs_cmdline_or_bootconfig_description")),
      h("div", { class: "banner info mono", style: { marginBottom: "10px", wordBreak: "break-all" } },
        t("susfs_cmdline_or_bootconfig_current", c.cmdline_or_bootconfig_path || t("susfs_cmdline_or_bootconfig_none"))
      ),
      h("div", { class: "btn-row" },
        h("button", {
          class: "btn btn-secondary",
          onClick: () => showPathDialog(
            t("susfs_cmdline_or_bootconfig_title"),
            t("susfs_path_label"),
            c.cmdline_or_bootconfig_path || "/data/adb/susfs_manager/fake_cmdline.txt",
            async (p) => { c.cmdline_or_bootconfig_path = p; await saveConfig(true); render(); }
          )
        }, t("susfs_cmdline_or_bootconfig_pick_file")),
        c.cmdline_or_bootconfig_path ? h("button", {
          class: "btn btn-danger btn-sm",
          onClick: async () => { c.cmdline_or_bootconfig_path = ""; await saveConfig(true); render(); }
        }, t("delete")) : null
      )
    );

    const backupCard = h("div", { class: "card" },
      h("div", { class: "card-title" }, t("susfs_backup_title")),
      h("p", { class: "card-sub", style: { marginBottom: "10px" } }, t("susfs_backup_description")),
      h("button", {
        class: "btn btn-primary",
        style: { width: "100%", marginBottom: "14px" },
        onClick: async () => {
          const ts = Date.now();
          const d = new Date(ts);
          const pad = (n) => String(n).padStart(2, "0");
          const fname = `susfs_backup_${d.getFullYear()}${pad(d.getMonth() + 1)}${pad(d.getDate())}_${pad(d.getHours())}${pad(d.getMinutes())}${pad(d.getSeconds())}.json`;
          const target = `/sdcard/Download/${fname}`;
          const payload = {
            version: rt.version || "v2.4.0",
            timestamp: ts,
            deviceInfo: rt.deviceInfo || "RMX3370RU",
            configurations: {
              uname_value: c.uname_value,
              build_time_value: c.build_time_value,
              auto_start_enabled: c.auto_start_enabled,
              sus_paths: c.sus_paths,
              sus_loop_paths: c.sus_loop_paths,
              sus_maps: c.sus_maps,
              priority_uid_filter: (c.priority_uid_filter || []).join(","),
              sus_path_uid_filter: (c.sus_path_uid_filter || []).join(","),
              enable_log: c.enable_log,
              execute_in_post_fs_data: c.execute_in_post_fs_data,
              kstat_configs: c.kstat_configs,
              add_kstat_paths: c.add_kstat_paths,
              hide_sus_mounts_for_all_procs: c.hide_sus_mounts_for_all_procs,
              enable_hide_bl: c.enable_hide_bl,
              enable_cleanup_residue: c.enable_cleanup_residue,
              enable_avc_log_spoofing: c.enable_avc_log_spoofing,
              cmdline_or_bootconfig_path: c.cmdline_or_bootconfig_path,
            }
          };
          setBusy(true);
          const r = await exec(`${CTL} backup-write ${shQuote(target)} ${shQuote(toBase64(JSON.stringify(payload, null, 2) + "\n"))}`);
          setBusy(false);
          if (r.errno === 0) toast(t("susfs_backup_success", fname));
          else toast(t("susfs_backup_failed", r.stderr || "write failed"));
        }
      }, t("susfs_backup_create")),

      h("div", { class: "card-title" }, t("susfs_restore_title")),
      h("p", { class: "card-sub", style: { marginBottom: "10px" } }, t("susfs_restore_description")),
      h("button", {
        class: "btn btn-secondary",
        style: { width: "100%" },
        onClick: async () => {
          setBusy(true);
          const res = await exec(`${CTL} backup-list`);
          setBusy(false);
          let files = [];
          try { files = JSON.parse(res.stdout); } catch (_) {}
          const customInp = h("input", { class: "input mono", placeholder: "/sdcard/Download/susfs_backup_....json or /data/adb/ksu/susfs_config" });
          const doRestore = async (fpath) => {
            if (!fpath) return;
            showConfirm(t("susfs_restore_confirm_title"), `${t("susfs_restore_confirm_description")}\n\n${fpath}`, async () => {
              setBusy(true);
              if (fpath.endsWith(".json")) {
                const r = await exec(`${CTL} file-read-b64 ${shQuote(fpath)}`);
                setBusy(false);
                if (r.errno !== 0 || !r.stdout.trim()) { toast(t("susfs_restore_failed", "cannot read file")); return; }
                try {
                  const obj = JSON.parse(fromBase64(r.stdout.trim()));
                  const cf = obj.configurations || obj;
                  const toArr = (v, sep) => Array.isArray(v) ? v : (typeof v === "string" && v ? v.split(sep).filter(Boolean) : []);
                  state.config = Object.assign(state.config, {
                    uname_value: cf.uname_value || "default",
                    build_time_value: cf.build_time_value || "default",
                    auto_start_enabled: Boolean(cf.auto_start_enabled),
                    execute_in_post_fs_data: Boolean(cf.execute_in_post_fs_data),
                    enable_log: Boolean(cf.enable_log),
                    hide_sus_mounts_for_all_procs: cf.hide_sus_mounts_for_all_procs !== false,
                    enable_hide_bl: Boolean(cf.enable_hide_bl),
                    enable_cleanup_residue: Boolean(cf.enable_cleanup_residue),
                    enable_avc_log_spoofing: Boolean(cf.enable_avc_log_spoofing),
                    cmdline_or_bootconfig_path: cf.cmdline_or_bootconfig_path || "",
                    sus_paths: toArr(cf.sus_paths, ";"),
                    sus_loop_paths: toArr(cf.sus_loop_paths, ";"),
                    sus_maps: toArr(cf.sus_maps, ";"),
                    kstat_configs: toArr(cf.kstat_configs, ";;"),
                    add_kstat_paths: toArr(cf.add_kstat_paths, ";"),
                    priority_uid_filter: toArr(cf.priority_uid_filter, ","),
                    sus_path_uid_filter: toArr(cf.sus_path_uid_filter, ","),
                  });
                  await saveConfig(true);
                  toast(t("susfs_restore_success"));
                  render();
                } catch (e) {
                  toast(t("susfs_restore_failed", e.message));
                }
              } else {
                const r = await exec(`${CTL} import-fsus ${shQuote(fpath)}`);
                setBusy(false);
                if (r.errno === 0) {
                  await loadAll();
                  if (state.runtime.loaded) await exec(`${CTL} apply`);
                  toast(t("susfs_restore_success"));
                } else {
                  toast(t("susfs_restore_failed", r.stderr || "FSUS import failed"));
                }
              }
            });
          };

          openModal(h("div", { style: { display: "flex", flexDirection: "column", gap: "10px" } },
            h("h3", { class: "modal-title" }, t("susfs_restore_select_file")),
            files.length ? h("div", { class: "app-list" }, files.map((f) =>
              h("div", { class: "app-row", onClick: () => { closeModal(); doRestore(f); } },
                h("div", { class: "app-pkg mono" }, f)
              )
            )) : h("div", { class: "card-sub" }, "No auto-detected backup files found."),
            h("div", { class: "field" }, h("label", null, t("susfs_path_label")), customInp),
            h("div", { class: "btn-row" },
              h("button", { class: "btn btn-secondary", onClick: closeModal }, t("cancel")),
              h("button", { class: "btn btn-primary", onClick: () => { const p = customInp.value.trim(); if (p) { closeModal(); doRestore(p); } } }, t("susfs_restore_confirm"))
            )
          ));
        }
      }, t("susfs_restore_select_file"))
    );

    const resetBtn = h("button", {
      class: "btn btn-danger",
      style: { width: "100%" },
      onClick: () => showConfirm(t("susfs_reset_confirm_title"), t("susfs_reset_confirm_msg"), async () => {
        setBusy(true);
        await exec(`${CTL} reset`);
        setBusy(false);
        await loadAll();
      })
    }, t("susfs_reset_confirm_title"));

    return [runtimeCard, descCard, editorCard, slotCard, cmdlineCard, backupCard, resetBtn];
  }

  function renderFeatureToggles() {
    const c = state.config;
    const canAuto = hasAutoStartConfig(c);
    const group = h("div", { class: "switch-group" },
      renderSwitch(t("susfs_enable_log_label"), t("susfs_log_config_description"), c.enable_log, async (v) => { c.enable_log = v; await saveConfig(true); render(); }),
      renderSwitch(t("susfs_autostart_title"), canAuto ? t("susfs_autostart_description") : t("susfs_autostart_requirement"), c.auto_start_enabled, async (v) => { c.auto_start_enabled = v; await saveConfig(false); render(); }, !(canAuto || c.auto_start_enabled)),
      renderSwitch(t("hide_bl_script"), t("hide_bl_script_description"), c.enable_hide_bl, async (v) => { c.enable_hide_bl = v; await saveConfig(false); render(); }),
      renderSwitch(t("cleanup_residue"), t("cleanup_residue_description"), c.enable_cleanup_residue, async (v) => { c.enable_cleanup_residue = v; await saveConfig(false); render(); }),
      renderSwitch(t("avc_log_spoofing"), t("avc_log_spoofing_description"), c.enable_avc_log_spoofing, async (v) => { c.enable_avc_log_spoofing = v; await saveConfig(true); render(); }),
      renderSwitch(
        t("susfs_hide_mounts_for_all_procs_label"),
        c.hide_sus_mounts_for_all_procs ? t("susfs_hide_mounts_for_all_procs_enabled_description") : t("susfs_hide_mounts_for_all_procs_disabled_description"),
        c.hide_sus_mounts_for_all_procs,
        async (v) => { c.hide_sus_mounts_for_all_procs = v; await saveConfig(true); render(); }
      ),
      renderSwitch(
        t("apatch_uid_mode_label"),
        c.apatch_uid_mode === "exclude" ? t("apatch_uid_mode_exclude") : t("apatch_uid_mode_non_su"),
        c.apatch_uid_mode === "exclude",
        async (v) => { c.apatch_uid_mode = v ? "exclude" : "non_su"; await saveConfig(true); render(); }
      )
    );

    return [
      h("div", { class: "banner info" }, t("config_status_explanation")),
      group,
      h("button", { class: "btn btn-primary", onClick: () => saveConfig(true) }, t("susfs_apply_all"))
    ];
  }

  function renderPathListTab({ items, fieldKey, addTitle, editTitle, emptyKey, resetTitle, resetMsg, warning, withAddApp = false }) {
    const out = [];
    if (warning) out.push(h("div", { class: "banner warn" }, warning));
    if (!items.length) {
      out.push(h("div", { class: "empty" }, t(emptyKey)));
    } else {
      items.slice().sort().forEach((p) => {
        out.push(h("div", { class: "item-card" },
          h("div", { class: "item-main" }, h("div", { class: "item-title mono" }, p)),
          h("div", { class: "item-actions" },
            h("button", {
              class: "btn btn-secondary btn-sm",
              onClick: () => showPathDialog(t(editTitle), t("susfs_path_label"), p, async (np) => {
                state.config[fieldKey] = items.filter((x) => x !== p).concat(np);
                await saveConfig(true); render();
              }, warning)
            }, t("edit")),
            h("button", {
              class: "btn btn-danger btn-sm",
              onClick: async () => {
                state.config[fieldKey] = items.filter((x) => x !== p);
                await saveConfig(true); render();
              }
            }, t("delete"))
          )
        ));
      });
    }

    const btns = [
      h("button", {
        class: "btn btn-primary",
        onClick: () => showPathDialog(t(addTitle), t("susfs_path_label"), "", async (np) => {
          if (!items.includes(np)) state.config[fieldKey] = items.concat(np);
          await saveConfig(true); render();
        }, warning)
      }, t(addTitle))
    ];

    if (withAddApp) {
      btns.push(h("button", {
        class: "btn btn-secondary",
        onClick: () => showAppPickerModal({
          title: t("susfs_add_app_path"),
          multi: true,
          selectedSet: [],
          onDone: async (pkgs) => {
            const added = new Set(state.config[fieldKey]);
            pkgs.forEach((pkg) => {
              added.add(`/sdcard/Android/data/${pkg}`);
              added.add(`/sdcard/Android/obb/${pkg}`);
            });
            state.config[fieldKey] = Array.from(added);
            await saveConfig(true); render();
          }
        })
      }, t("susfs_add_app_path")));
    }

    out.push(h("div", { class: "btn-row" }, btns));
    if (items.length) {
      out.push(h("button", {
        class: "btn btn-danger",
        onClick: () => showConfirm(t(resetTitle), t(resetMsg), async () => {
          state.config[fieldKey] = [];
          await saveConfig(true); render();
        })
      }, t(resetTitle)));
    }
    return out;
  }

  function renderUidFilterTab({ fieldKey, titleKey, descKey, warnKey, appsKey, emptyKey, selectKey, clearKey }) {
    const list = state.config[fieldKey] || [];
    const out = [
      h("div", { class: "card" },
        h("div", { class: "card-title" }, t(titleKey)),
        h("p", { class: "card-sub" }, t(descKey))
      ),
      h("div", { class: "banner warn" }, t(warnKey)),
      h("div", { class: "section-hdr" }, h("span", null, t(appsKey)), h("span", null, String(list.length)))
    ];

    if (!list.length) {
      out.push(h("div", { class: "empty" }, t(emptyKey)));
    } else {
      list.slice().sort().forEach((pkg) => {
        out.push(h("div", { class: "item-card" },
          h("div", { class: "item-main" }, h("div", { class: "item-title mono" }, pkg)),
          h("button", {
            class: "btn btn-danger btn-sm",
            onClick: async () => {
              state.config[fieldKey] = list.filter((x) => x !== pkg);
              await saveConfig(true); render();
            }
          }, t("delete"))
        ));
      });
    }

    out.push(h("div", { class: "btn-row" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showAppPickerModal({
          title: t(selectKey),
          multi: true,
          selectedSet: list,
          onDone: async (pkgs) => {
            state.config[fieldKey] = pkgs;
            await saveConfig(true); render();
          }
        })
      }, t(selectKey)),
      list.length ? h("button", {
        class: "btn btn-danger",
        onClick: async () => {
          state.config[fieldKey] = [];
          await saveConfig(true); render();
        }
      }, t(clearKey)) : null
    ));
    return out;
  }

  function renderKstatTab() {
    const c = state.config;
    const out = [
      h("div", { class: "card" },
        h("div", { class: "card-title" }, t("kstat_config_description_title")),
        h("p", { class: "card-sub" }, [
          t("kstat_config_description_add_statically"),
          t("kstat_config_description_add"),
          t("kstat_config_description_update"),
          t("kstat_config_description_update_full_clone")
        ].join("\n"))
      )
    ];

    if (c.kstat_configs.length) {
      out.push(h("div", { class: "section-hdr" }, h("span", null, t("static_kstat_config")), h("span", null, String(c.kstat_configs.length))));
      c.kstat_configs.forEach((line) => {
        const parts = line.split("|");
        out.push(h("div", { class: "item-card" },
          h("div", { class: "item-main" },
            h("div", { class: "item-title mono" }, parts[0] || line),
            h("div", { class: "item-sub mono" }, `ino=${parts[1] || "def"} size=${parts[4] || "def"} mtime=${parts[7] || "def"}`)
          ),
          h("div", { class: "item-actions" },
            h("button", {
              class: "btn btn-secondary btn-sm",
              onClick: () => showKstatStaticModal(line, async (nl) => {
                c.kstat_configs = c.kstat_configs.filter((x) => x !== line).concat(nl);
                await saveConfig(true); render();
              })
            }, t("edit")),
            h("button", {
              class: "btn btn-danger btn-sm",
              onClick: async () => { c.kstat_configs = c.kstat_configs.filter((x) => x !== line); await saveConfig(true); render(); }
            }, t("delete"))
          )
        ));
      });
    }

    if (c.add_kstat_paths.length) {
      out.push(h("div", { class: "section-hdr" }, h("span", null, t("kstat_path_management")), h("span", null, String(c.add_kstat_paths.length))));
      c.add_kstat_paths.forEach((p) => {
        out.push(h("div", { class: "item-card" },
          h("div", { class: "item-main" }, h("div", { class: "item-title mono" }, p)),
          h("div", { class: "item-actions" },
            h("button", {
              class: "btn btn-secondary btn-sm",
              onClick: async () => {
                setBusy(true);
                const r = await exec(`${CTL} kstat-update ${shQuote(p)}`);
                setBusy(false);
                toast(r.errno === 0 ? t("susfs_applied_ok") : t("susfs_command_failed"));
              }
            }, t("update")),
            h("button", {
              class: "btn btn-danger btn-sm",
              onClick: async () => { c.add_kstat_paths = c.add_kstat_paths.filter((x) => x !== p); await saveConfig(true); render(); }
            }, t("delete"))
          )
        ));
      });
    }

    if (!c.kstat_configs.length && !c.add_kstat_paths.length) {
      out.push(h("div", { class: "empty" }, t("no_kstat_config_message")));
    }

    out.push(h("div", { class: "btn-row" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showPathDialog(t("add_kstat_path_title"), t("susfs_path_label"), "", async (p) => {
          if (!c.add_kstat_paths.includes(p)) c.add_kstat_paths = c.add_kstat_paths.concat(p);
          await saveConfig(true); render();
        })
      }, t("add_kstat_path_title")),
      h("button", {
        class: "btn btn-secondary",
        onClick: () => showKstatStaticModal("", async (nl) => {
          c.kstat_configs = c.kstat_configs.concat(nl);
          await saveConfig(true); render();
        })
      }, t("add_kstat_statically_title"))
    ));

    if (c.kstat_configs.length || c.add_kstat_paths.length) {
      out.push(h("button", {
        class: "btn btn-danger",
        onClick: () => showConfirm(t("reset_kstat_config_title"), t("reset_kstat_config_message"), async () => {
          c.kstat_configs = []; c.add_kstat_paths = [];
          await saveConfig(true); render();
        })
      }, t("reset_kstat_config_title")));
    }
    return out;
  }

  function renderEnabledFeaturesTab() {
    const activeSet = new Set(state.runtime.enabledFeatures || []);
    const enabledCount = ALL_FEATURES.filter((f) => activeSet.has(f)).length;
    const out = [
      h("div", { class: "card" },
        h("div", { class: "card-title" }, t("susfs_tab_enabled_features")),
        h("p", { class: "card-sub" }, t("susfs_enabled_features_description")),
        h("div", { style: { marginTop: "8px", fontWeight: "700", color: "var(--primary)" } },
          t("susfs_features_summary", enabledCount, ALL_FEATURES.length)
        )
      )
    ];

    ALL_FEATURES.forEach((f) => {
      const on = activeSet.has(f);
      out.push(h("div", { class: "item-card" },
        h("div", { class: "item-main" }, h("div", { class: "item-title mono" }, f)),
        h("span", { class: `badge ${on ? "on" : "off"}` }, on ? t("susfs_feature_enabled") : t("susfs_feature_disabled"))
      ));
    });

    out.push(h("button", { class: "btn btn-secondary", onClick: loadAll }, t("refresh")));
    return out;
  }

  function render() {
    document.documentElement.dataset.theme = state.theme;
    document.getElementById("btn-theme").textContent = state.theme === "miuix" ? "Miuix" : "M3";
    document.getElementById("btn-lang").textContent = state.lang.toUpperCase();
    document.getElementById("app-title").textContent = t("extension_susfs_title");
    document.getElementById("ver-badge").textContent = state.runtime.loaded ? state.runtime.version : "OFFLINE";
    document.getElementById("tab-select-label").textContent = t("susfs_config_title");

    const warnEl = document.getElementById("kpm-warning");
    if (!state.runtime.loaded) {
      warnEl.style.display = "flex";
      warnEl.textContent = t("susfs_kpm_not_loaded");
    } else {
      warnEl.style.display = "none";
    }

    const sel = document.getElementById("tab-select");
    sel.replaceChildren(...TABS.map((tb) => h("option", { value: tb.id }, t(tb.key))));
    sel.value = state.tab;

    const root = document.getElementById("tab-content");
    let nodes = [];
    switch (state.tab) {
      case "basic_settings": nodes = renderBasicSettings(); break;
      case "feature_toggles": nodes = renderFeatureToggles(); break;
      case "sus_paths":
        nodes = renderPathListTab({
          items: state.config.sus_paths, fieldKey: "sus_paths",
          addTitle: "susfs_add_sus_path", editTitle: "susfs_edit_sus_path",
          emptyKey: "susfs_no_paths_configured", resetTitle: "susfs_reset_paths_title",
          resetMsg: "susfs_reset_paths_message", withAddApp: true
        }); break;
      case "sus_path_uid_filter":
        nodes = renderUidFilterTab({
          fieldKey: "sus_path_uid_filter", titleKey: "susfs_sus_path_uid_filter",
          descKey: "susfs_sus_path_uid_filter_description", warnKey: "susfs_sus_path_uid_filter_warning",
          appsKey: "susfs_sus_path_uid_filter_apps", emptyKey: "susfs_sus_path_uid_filter_empty",
          selectKey: "susfs_sus_path_uid_filter_select", clearKey: "susfs_sus_path_uid_filter_clear"
        }); break;
      case "sus_loop_paths":
        nodes = renderPathListTab({
          items: state.config.sus_loop_paths, fieldKey: "sus_loop_paths",
          addTitle: "susfs_add_sus_loop_path", editTitle: "susfs_edit_sus_loop_path",
          emptyKey: "susfs_no_loop_paths_configured", resetTitle: "susfs_reset_loop_paths_title",
          resetMsg: "susfs_reset_loop_paths_message", warning: t("susfs_loop_path_restriction_warning")
        }); break;
      case "sus_maps":
        nodes = renderPathListTab({
          items: state.config.sus_maps, fieldKey: "sus_maps",
          addTitle: "susfs_add_sus_map", editTitle: "susfs_edit_sus_map",
          emptyKey: "susfs_no_sus_maps_configured", resetTitle: "susfs_reset_sus_maps_title",
          resetMsg: "susfs_reset_sus_maps_message"
        }); break;
      case "kstat_config": nodes = renderKstatTab(); break;
      case "priority_uid_filter":
        nodes = renderUidFilterTab({
          fieldKey: "priority_uid_filter", titleKey: "susfs_priority_uid_filter",
          descKey: "susfs_priority_uid_filter_description", warnKey: "susfs_priority_uid_filter_warning",
          appsKey: "susfs_priority_uid_filter_apps", emptyKey: "susfs_priority_uid_filter_empty",
          selectKey: "susfs_priority_uid_filter_select", clearKey: "susfs_priority_uid_filter_clear"
        }); break;
      case "enabled_features": nodes = renderEnabledFeaturesTab(); break;
    }
    root.replaceChildren(...nodes);
  }

  document.addEventListener("DOMContentLoaded", () => {
    document.getElementById("tab-select").addEventListener("change", (e) => {
      state.tab = e.target.value;
      render();
    });
    document.getElementById("btn-theme").addEventListener("click", () => {
      state.theme = state.theme === "miuix" ? "material" : "miuix";
      localStorage.setItem("susfs_theme", state.theme);
      render();
    });
    document.getElementById("btn-lang").addEventListener("click", () => {
      state.lang = state.lang === "en" ? "vi" : "en";
      localStorage.setItem("susfs_lang", state.lang);
      render();
    });
    document.getElementById("btn-refresh").addEventListener("click", loadAll);
    document.getElementById("modal-backdrop").addEventListener("click", (e) => {
      if (e.target.id === "modal-backdrop") closeModal();
    });
    loadAll();
  });
})();
