/* 1:1 Native SukiSU-Nova SuSFS WebUI for APatch */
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

  const ICONS = {
    info: "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm1 15h-2v-6h2v6zm0-8h-2V7h2v2z",
    folder: "M10 4H4c-1.1 0-2 .9-2 2v12c0 1.1.9 2 2 2h16c1.1 0 2-.9 2-2V8c0-1.1-.9-2-2-2h-8l-2-2z",
    apps: "M4 8h4V4H4v4zm6 12h4v-4h-4v4zm-6 0h4v-4H4v4zm0-6h4v-4H4v4zm6 0h4v-4h-4v4zm6-10v4h4V4h-4zm-6 4h4V4h-4v4zm6 6h4v-4h-4v4zm0 6h4v-4h-4v4z",
    loop: "M12 4V1L8 5l4 4V6c3.31 0 6 2.69 6 6 0 1.01-.25 1.97-.7 2.8l1.46 1.46A7.93 7.93 0 0 0 20 12c0-4.42-3.58-8-8-8zm0 14c-3.31 0-6-2.69-6-6 0-1.01.25-1.97.7-2.8L5.24 7.74A7.93 7.93 0 0 0 4 12c0 4.42 3.58 8 8 8v3l4-4-4-4v3z",
    layers: "M11.99 18.54l-7.37-5.73L3 14.07l9 7 9-7-1.63-1.27-7.38 5.74zM12 16l7.36-5.73L21 9l-9-7-9 7 1.63 1.27L12 16z",
    security: "M12 1L3 5v6c0 5.55 3.84 10.74 9 12 5.16-1.26 9-6.45 9-12V5l-9-4z",
    voff: "M12 7c2.76 0 5 2.24 5 5 0 .65-.13 1.26-.36 1.83l2.92 2.92c1.51-1.26 2.7-2.89 3.43-4.75-1.73-4.39-6-7.5-11-7.5-1.4 0-2.74.25-3.98.7l2.16 2.16C10.74 7.13 11.35 7 12 7zM2 4.27l2.28 2.28.46.46A11.8 11.8 0 0 0 1 12c1.73 4.39 6 7.5 11 7.5 1.55 0 3.03-.3 4.38-.84l.42.42L19.73 22 21 20.73 3.27 3 2 4.27z",
    settings: "M19.14 12.94c.04-.31.06-.63.06-.94 0-.31-.02-.63-.06-.94l2.03-1.58a.49.49 0 0 0 .12-.61l-1.92-3.32a.49.49 0 0 0-.59-.22l-2.39.96a7.03 7.03 0 0 0-1.62-.94l-.36-2.54a.48.48 0 0 0-.48-.41h-3.84a.48.48 0 0 0-.48.41l-.36 2.54c-.59.24-1.13.57-1.62.94l-2.39-.96a.49.49 0 0 0-.59.22L2.74 8.87a.48.48 0 0 0 .12.61l2.03 1.58c-.04.31-.06.63-.06.94s.02.63.06.94l-2.03 1.58a.49.49 0 0 0-.12.61l1.92 3.32c.12.22.37.29.59.22l2.39-.96c.5.38 1.03.7 1.62.94l.36 2.54c.05.24.24.41.48.41h3.84c.24 0 .44-.17.47-.41l.36-2.54c.59-.24 1.13-.56 1.62-.94l2.39.96c.22.08.47 0 .59-.22l1.92-3.32a.49.49 0 0 0-.12-.61l-2.01-1.58zM12 15.6A3.6 3.6 0 1 1 12 8.4a3.6 3.6 0 0 1 0 7.2z",
    edit: "M3 17.25V21h3.75L17.81 9.94l-3.75-3.75L3 17.25zM20.71 7.04a1 1 0 0 0 0-1.41l-2.34-2.34a1 1 0 0 0-1.41 0l-1.83 1.83 3.75 3.75 1.83-1.83z",
    del: "M6 19c0 1.1.9 2 2 2h8c1.1 0 2-.9 2-2V7H6v12zM19 4h-3.5l-1-1h-5l-1 1H5v2h14V4z",
    sync: "M12 4V1L8 5l4 4V6c3.31 0 6 2.69 6 6 0 1.01-.25 1.97-.7 2.8l1.46 1.46A7.93 7.93 0 0 0 20 12c0-4.42-3.58-8-8-8zm0 14c-3.31 0-6-2.69-6-6 0-1.01.25-1.97.7-2.8L5.24 7.74A7.93 7.93 0 0 0 4 12c0 4.42 3.58 8 8 8v3l4-4-4-4v3z",
    check: "M9 16.17 4.83 12l-1.42 1.41L9 19 21 7l-1.41-1.41z",
    unfold: "M12 5.83 15.17 9l1.41-1.41L12 3 7.41 7.59 8.83 9 12 5.83zm0 12.34L8.83 15l-1.41 1.41L12 21l4.59-4.59L15.17 15 12 18.17z",
  };

  let cbSeq = 0;
  const state = {
    theme: localStorage.getItem("susfs_theme") || "miuix",
    lang: localStorage.getItem("susfs_lang") || "en",
    tab: "basic_settings",
    busy: false,
    runtime: { loaded: false, version: "Unknown", variant: "Unknown", implementation: "KPM", activeSlot: "", kernelRelease: "", kernelVersion: "", deviceInfo: "", enabledFeatures: [] },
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
    args.forEach((a, i) => { s = s.replace(`%${i + 1}$d`, String(a)).replace("%s", String(a)); });
    return s;
  };

  const shQuote = (s) => "'" + String(s).replace(/'/g, "'\\''") + "'";
  const toBase64 = (str) => btoa(unescape(encodeURIComponent(str)));
  const fromBase64 = (b64) => decodeURIComponent(escape(atob(b64)));

  function svgIcon(name, cls = "") {
    const ns = "http://www.w3.org/2000/svg";
    const s = document.createElementNS(ns, "svg");
    s.setAttribute("viewBox", "0 0 24 24");
    if (cls) s.setAttribute("class", cls);
    const p = document.createElementNS(ns, "path");
    p.setAttribute("d", ICONS[name] || ICONS.info);
    s.appendChild(p);
    return s;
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
          resolve({ errno: 1, stdout: "", stderr: "ksu.exec unavailable" });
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
      try { ksu.toast(msg); return; } catch (_) {}
    }
    const el = document.getElementById("toast");
    el.textContent = msg;
    el.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => el.classList.remove("show"), 2400);
  }

  function setBusy(v) {
    state.busy = v;
    document.getElementById("progress-bar").classList.toggle("active", v);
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
    return [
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
    ].join("\n") + "\n";
  }

  async function saveConfig(applyLive = true) {
    setBusy(true);
    try {
      const r1 = await exec(`${CTL} save-config ${shQuote(toBase64(JSON.stringify(state.config, null, 2) + "\n"))} ${shQuote(toBase64(configToEnv(state.config)))}`);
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
      if (st.errno === 0 && st.stdout.trim().startsWith("{")) Object.assign(state.runtime, JSON.parse(st.stdout));
      if (cfg.errno === 0 && cfg.stdout.trim().startsWith("{")) Object.assign(state.config, JSON.parse(cfg.stdout));
    } catch (_) {}
    finally { setBusy(false); render(); }
  }

  async function ensureAppsLoaded() {
    if (state.apps) return state.apps;
    setBusy(true);
    const res = await exec(`${CTL} list-apps`);
    setBusy(false);
    try { state.apps = JSON.parse(res.stdout).sort((a, b) => a.pkg.localeCompare(b.pkg)); }
    catch (_) { state.apps = []; }
    return state.apps;
  }

  /* ---- NATIVE POPUP & DIALOGS ---- */

  function openPopup(items) {
    const menu = document.getElementById("popup-menu");
    menu.replaceChildren(...items.map((it) =>
      h("button", {
        type: "button",
        class: `popup-item${it.selected ? " selected" : ""}`,
        onClick: () => { closePopup(); it.onClick(); }
      }, h("span", null, it.label), it.selected ? svgIcon("check") : null)
    ));
    document.getElementById("popup-backdrop").classList.add("open");
  }
  function closePopup() { document.getElementById("popup-backdrop").classList.remove("open"); }

  function openDialog(node) {
    document.getElementById("dialog-box").replaceChildren(node);
    document.getElementById("dialog-backdrop").classList.add("open");
  }
  function closeDialog() { document.getElementById("dialog-backdrop").classList.remove("open"); }

  function textField(label, value, placeholder = "", onInput = null) {
    const inp = h("input", { class: "tf-input", value: value || "", placeholder });
    if (onInput) inp.addEventListener("input", () => onInput(inp.value));
    return { wrap: h("div", { class: "tf-wrap" }, h("span", { class: "tf-label" }, label), inp), inp };
  }

  function showConfirm(title, message, onConfirm, confirmLabel = null) {
    openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "14px" } },
      h("h2", { class: "dialog-title" }, title),
      h("p", { class: "card-desc" }, message),
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
        h("button", { class: "btn btn-primary", onClick: async () => { closeDialog(); await onConfirm(); } }, confirmLabel || t("confirm"))
      )
    ));
  }

  function showPathDialog(title, label, initial, onSave, warning = null) {
    const f = textField(label, initial, "/...");
    openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "14px" } },
      h("h2", { class: "dialog-title" }, title),
      warning ? h("div", { class: "card-warn" }, warning) : null,
      f.wrap,
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
        h("button", {
          class: "btn btn-primary",
          onClick: async () => {
            const v = f.inp.value.trim();
            if (!v.startsWith("/")) { toast("Path must start with /"); return; }
            closeDialog();
            await onSave(v);
          }
        }, t("susfs_save"))
      )
    ));
    setTimeout(() => f.inp.focus(), 50);
  }

  async function showAppPicker({ title, selectedSet, onDone }) {
    const apps = await ensureAppsLoaded();
    const chosen = new Set(selectedSet || []);
    let query = "";
    let showSys = false;

    const sf = textField(t("search_apps"), "", "com.example...");
    const sysChk = h("input", { type: "checkbox" });
    const listEl = h("div", { class: "app-list" });

    const draw = () => {
      listEl.replaceChildren();
      apps.filter((a) => (showSys || !a.system || chosen.has(a.pkg)) &&
        (!query || a.pkg.toLowerCase().includes(query) || String(a.uid).includes(query)))
        .slice(0, 200)
        .forEach((a) => {
          const chk = h("input", { type: "checkbox", checked: chosen.has(a.pkg) });
          const toggle = () => {
            if (chosen.has(a.pkg)) chosen.delete(a.pkg); else chosen.add(a.pkg);
            chk.checked = chosen.has(a.pkg);
          };
          chk.addEventListener("click", (e) => { e.stopPropagation(); if (chk.checked) chosen.add(a.pkg); else chosen.delete(a.pkg); });
          listEl.appendChild(h("div", { class: "app-row", onClick: toggle },
            chk,
            h("div", null, h("div", { class: "app-pkg" }, a.pkg), h("div", { class: "app-uid" }, `UID ${a.uid}`))
          ));
        });
    };
    sf.inp.addEventListener("input", () => { query = sf.inp.value.trim().toLowerCase(); draw(); });
    sysChk.addEventListener("change", () => { showSys = sysChk.checked; draw(); });
    draw();

    openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
      h("h2", { class: "dialog-title" }, title),
      sf.wrap,
      h("label", { style: { display: "flex", alignItems: "center", gap: "8px", fontSize: "13px", color: "var(--text-2)" } }, sysChk, t("show_system_apps")),
      listEl,
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
        h("button", { class: "btn btn-primary", onClick: async () => { closeDialog(); await onDone(Array.from(chosen)); } }, t("confirm"))
      )
    ));
  }

  function showKstatStaticDialog(initialLine, onSave) {
    const parts = (initialLine || "||||||||||||").split("|");
    const fields = [
      textField(t("susfs_path_label"), parts[0], "/system/..."),
      textField("spoofed_ino", parts[1], "default"),
      textField("spoofed_dev", parts[2], "default"),
      textField("spoofed_nlink", parts[3], "default"),
      textField("spoofed_size", parts[4], "default"),
      textField("atime_tv_sec", parts[5], "default"),
      textField("atime_tv_nsec", parts[6], "default"),
      textField("mtime_tv_sec", parts[7], "default"),
      textField("mtime_tv_nsec", parts[8], "default"),
      textField("ctime_tv_sec", parts[9], "default"),
      textField("ctime_tv_nsec", parts[10], "default"),
      textField("spoofed_blocks", parts[11], "default"),
      textField("spoofed_blksize", parts[12], "default"),
    ];
    openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "10px" } },
      h("h2", { class: "dialog-title" }, initialLine ? t("edit_kstat_statically_title") : t("add_kstat_statically_title")),
      fields[0].wrap,
      h("div", { class: "sec-title" }, t("kstat_section_identity")),
      fields[1].wrap, fields[2].wrap, fields[3].wrap,
      h("div", { class: "sec-title" }, t("kstat_section_storage")),
      fields[4].wrap, fields[11].wrap, fields[12].wrap,
      h("div", { class: "sec-title" }, t("kstat_section_timestamps")),
      fields[5].wrap, fields[6].wrap, fields[7].wrap, fields[8].wrap, fields[9].wrap, fields[10].wrap,
      h("div", { class: "btn-row" },
        h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
        h("button", {
          class: "btn btn-primary",
          onClick: async () => {
            const p = fields[0].inp.value.trim();
            if (!p.startsWith("/")) { toast("Path must start with /"); return; }
            const vals = fields.map((f, i) => i === 0 ? p : (f.inp.value.trim() || "default"));
            closeDialog();
            await onSave(vals.join("|"));
          }
        }, t("susfs_save"))
      )
    ));
  }

  /* ---- REUSABLE NATIVE COMPONENTS ---- */

  function descCard(title, description, warning = null) {
    return h("div", { class: "card" },
      h("div", { class: "card-hdr" }, svgIcon("info"), h("h3", { class: "card-title" }, title)),
      h("p", { class: "card-desc" }, description),
      warning ? h("div", { class: "card-warn" }, warning) : null
    );
  }

  function sectionHeader(title, iconName, count) {
    return h("div", { class: "sec-hdr" },
      h("div", { class: "sec-left" }, svgIcon(iconName), h("span", { class: "sec-title" }, title)),
      h("span", { class: "sec-count" }, String(count))
    );
  }

  function switchRow(title, summary, checked, onChange, disabled = false) {
    const inp = h("input", { type: "checkbox", checked, disabled });
    inp.addEventListener("change", () => onChange(inp.checked));
    return h("div", { class: "switch-row" },
      h("div", { class: "switch-text" },
        h("div", { class: "switch-title" }, title),
        summary ? h("div", { class: "switch-summary" }, summary) : null
      ),
      h("label", { class: "toggle" }, inp, h("span", { class: "toggle-track" }))
    );
  }

  function pathItemCard(path, iconName, onEdit, onDelete) {
    return h("div", { class: "item-card" },
      svgIcon(iconName, "item-icon"),
      h("div", { class: "item-main" }, h("div", { class: "item-title" }, path)),
      h("div", { class: "item-actions" },
        onEdit ? h("button", { class: "icon-btn sm", type: "button", title: t("edit"), onClick: onEdit }, svgIcon("edit")) : null,
        h("button", { class: "icon-btn sm danger", type: "button", title: t("delete"), onClick: onDelete }, svgIcon("del"))
      )
    );
  }

  /* ---- 9 TABS (1:1 SukiSU-Nova) ---- */

  function renderBasicSettings() {
    const c = state.config;
    const rt = state.runtime;
    const uField = textField(t("susfs_uname_label"), c.uname_value, "default");
    const btField = textField(t("susfs_build_time_label"), c.build_time_value, "default");

    const locCard = h("div", { class: "card flush" },
      h("button", {
        type: "button", class: "pref-row",
        onClick: () => openPopup([
          { label: t("susfs_execution_location_service"), selected: !c.execute_in_post_fs_data, onClick: async () => { c.execute_in_post_fs_data = false; await saveConfig(false); render(); } },
          { label: t("susfs_execution_location_post_fs_data"), selected: c.execute_in_post_fs_data, onClick: async () => { c.execute_in_post_fs_data = true; await saveConfig(false); render(); } },
        ])
      },
        h("span", { class: "pref-title" }, t("susfs_execution_location_label")),
        h("span", { class: "pref-right" },
          h("span", null, c.execute_in_post_fs_data ? t("susfs_execution_location_post_fs_data") : t("susfs_execution_location_service")),
          svgIcon("unfold")
        )
      )
    );

    const applyBtn = h("button", {
      class: "btn btn-primary",
      onClick: async () => {
        c.uname_value = uField.inp.value.trim() || "default";
        c.build_time_value = btField.inp.value.trim() || "default";
        await saveConfig(true);
        render();
      }
    }, t("susfs_apply"));

    const slotCard = h("div", { class: "card" },
      h("div", { class: "card-hdr" }, svgIcon("info"), h("h3", { class: "card-title" }, t("susfs_slot_info_title"))),
      h("p", { class: "card-desc", style: { marginBottom: "12px" } }, t("susfs_slot_info_description")),
      h("button", {
        class: "btn btn-surface", style: { width: "100%" },
        onClick: () => openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
          h("h2", { class: "dialog-title" }, t("susfs_slot_info_title")),
          h("p", { class: "card-desc" }, t("susfs_slot_draft_hint")),
          h("div", { class: "card" },
            h("div", { style: { display: "flex", justifyContent: "space-between", alignItems: "center", marginBottom: "8px" } },
              h("strong", null, rt.activeSlot && rt.activeSlot !== "non-ab" ? `Slot ${rt.activeSlot}` : "Boot"),
              h("span", { class: "feat-chip on" }, t("susfs_slot_current_badge"))
            ),
            h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_uname_label")), h("span", { class: "kv-v" }, rt.kernelRelease)),
            h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_build_time_label")), h("span", { class: "kv-v" }, rt.kernelVersion)),
            h("div", { class: "btn-row", style: { marginTop: "12px" } },
              h("button", { class: "btn btn-surface", onClick: () => { uField.inp.value = rt.kernelRelease; c.uname_value = rt.kernelRelease; closeDialog(); toast(t("susfs_slot_value_filled")); } }, t("susfs_slot_use_uname")),
              h("button", { class: "btn btn-surface", onClick: () => { btField.inp.value = rt.kernelVersion; c.build_time_value = rt.kernelVersion; closeDialog(); toast(t("susfs_slot_value_filled")); } }, t("susfs_slot_use_build_time"))
            )
          ),
          h("button", { class: "btn btn-primary", onClick: closeDialog }, t("confirm"))
        ))
      }, t("susfs_slot_info_title"))
    );

    const cmdlineCard = h("div", { class: "card" },
      h("div", { class: "card-hdr" }, h("h3", { class: "card-title", style: { color: "var(--primary)" } }, t("susfs_cmdline_or_bootconfig_title"))),
      h("p", { class: "card-desc", style: { marginBottom: "10px" } }, t("susfs_cmdline_or_bootconfig_description")),
      h("div", { class: "note-card", style: { background: "var(--surface-2)", marginBottom: "10px", wordBreak: "break-all" } },
        t("susfs_cmdline_or_bootconfig_current", c.cmdline_or_bootconfig_path || t("susfs_cmdline_or_bootconfig_none"))
      ),
      h("div", { class: "btn-row" },
        h("button", {
          class: "btn btn-surface",
          onClick: () => showPathDialog(t("susfs_cmdline_or_bootconfig_title"), t("susfs_path_label"), c.cmdline_or_bootconfig_path || "/data/adb/susfs_manager/fake_cmdline.txt", async (p) => {
            c.cmdline_or_bootconfig_path = p; await saveConfig(true); render();
          })
        }, t("susfs_cmdline_or_bootconfig_pick_file")),
        c.cmdline_or_bootconfig_path ? h("button", {
          class: "icon-btn danger", title: t("delete"),
          onClick: async () => { c.cmdline_or_bootconfig_path = ""; await saveConfig(true); render(); }
        }, svgIcon("del")) : null
      )
    );

    /* Compact 1:1 BackupRestoreComponentMiuix: 2 buttons inside 1 card */
    const backupCard = h("div", { class: "card", style: { padding: "12px" } },
      h("div", { class: "btn-row" },
        h("button", {
          class: "btn btn-surface",
          onClick: () => showConfirm(t("susfs_backup_title"), t("susfs_backup_description"), async () => {
            const ts = Date.now(), d = new Date(ts), pad = (n) => String(n).padStart(2, "0");
            const fname = `SuSFS_Config_${d.getFullYear()}${pad(d.getMonth() + 1)}${pad(d.getDate())}_${pad(d.getHours())}${pad(d.getMinutes())}${pad(d.getSeconds())}.json`;
            const target = `/sdcard/Download/${fname}`;
            const payload = {
              version: rt.version || "v2.4.0", timestamp: ts, deviceInfo: rt.deviceInfo || "Android",
              configurations: {
                uname_value: c.uname_value, build_time_value: c.build_time_value, auto_start_enabled: c.auto_start_enabled,
                sus_paths: c.sus_paths, sus_loop_paths: c.sus_loop_paths, sus_maps: c.sus_maps,
                priority_uid_filter: (c.priority_uid_filter || []).join(","), sus_path_uid_filter: (c.sus_path_uid_filter || []).join(","),
                enable_log: c.enable_log, execute_in_post_fs_data: c.execute_in_post_fs_data,
                kstat_configs: c.kstat_configs, add_kstat_paths: c.add_kstat_paths,
                hide_sus_mounts_for_all_procs: c.hide_sus_mounts_for_all_procs, enable_hide_bl: c.enable_hide_bl,
                enable_cleanup_residue: c.enable_cleanup_residue, enable_avc_log_spoofing: c.enable_avc_log_spoofing,
                cmdline_or_bootconfig_path: c.cmdline_or_bootconfig_path,
              }
            };
            setBusy(true);
            const r = await exec(`${CTL} backup-write ${shQuote(target)} ${shQuote(toBase64(JSON.stringify(payload, null, 2) + "\n"))}`);
            setBusy(false);
            toast(r.errno === 0 ? t("susfs_backup_success", fname) : t("susfs_backup_failed", r.stderr || "error"));
          }, t("susfs_backup_create"))
        }, t("susfs_backup_title")),
        h("button", {
          class: "btn btn-surface",
          onClick: async () => {
            setBusy(true);
            const res = await exec(`${CTL} backup-list`);
            setBusy(false);
            let files = []; try { files = JSON.parse(res.stdout); } catch (_) {}
            const cf = textField(t("susfs_path_label"), "", "/sdcard/Download/...");
            const doRestore = (fpath) => showConfirm(t("susfs_restore_confirm_title"), `${t("susfs_restore_confirm_description")}\n\n${fpath}`, async () => {
              setBusy(true);
              if (fpath.endsWith(".json") || fpath.endsWith(".susfs_backup")) {
                const r = await exec(`${CTL} file-read-b64 ${shQuote(fpath)}`);
                setBusy(false);
                if (r.errno !== 0 || !r.stdout.trim()) { toast(t("susfs_restore_failed", "read error")); return; }
                try {
                  const obj = JSON.parse(fromBase64(r.stdout.trim()));
                  const cfg = obj.configurations || obj;
                  const arr = (v, sep) => Array.isArray(v) ? v : (typeof v === "string" && v ? v.split(sep).filter(Boolean) : []);
                  Object.assign(state.config, {
                    uname_value: cfg.uname_value || "default", build_time_value: cfg.build_time_value || "default",
                    auto_start_enabled: Boolean(cfg.auto_start_enabled), execute_in_post_fs_data: Boolean(cfg.execute_in_post_fs_data),
                    enable_log: Boolean(cfg.enable_log), hide_sus_mounts_for_all_procs: cfg.hide_sus_mounts_for_all_procs !== false,
                    enable_hide_bl: Boolean(cfg.enable_hide_bl), enable_cleanup_residue: Boolean(cfg.enable_cleanup_residue),
                    enable_avc_log_spoofing: Boolean(cfg.enable_avc_log_spoofing), cmdline_or_bootconfig_path: cfg.cmdline_or_bootconfig_path || "",
                    sus_paths: arr(cfg.sus_paths, ";"), sus_loop_paths: arr(cfg.sus_loop_paths, ";"), sus_maps: arr(cfg.sus_maps, ";"),
                    kstat_configs: arr(cfg.kstat_configs, ";;"), add_kstat_paths: arr(cfg.add_kstat_paths, ";"),
                    priority_uid_filter: arr(cfg.priority_uid_filter, ","), sus_path_uid_filter: arr(cfg.sus_path_uid_filter, ","),
                  });
                  await saveConfig(true); toast(t("susfs_restore_success")); render();
                } catch (e) { toast(t("susfs_restore_failed", e.message)); }
              } else {
                const r = await exec(`${CTL} import-fsus ${shQuote(fpath)}`);
                setBusy(false);
                if (r.errno === 0) { await loadAll(); if (state.runtime.loaded) await exec(`${CTL} apply`); toast(t("susfs_restore_success")); }
                else toast(t("susfs_restore_failed", r.stderr || "import failed"));
              }
            }, t("susfs_restore_confirm"));

            openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
              h("h2", { class: "dialog-title" }, t("susfs_restore_title")),
              h("p", { class: "card-desc" }, t("susfs_restore_description")),
              files.length ? h("div", { class: "app-list" }, files.map((f) =>
                h("div", { class: "app-row", onClick: () => { closeDialog(); doRestore(f); } }, h("div", { class: "app-pkg" }, f))
              )) : null,
              cf.wrap,
              h("div", { class: "btn-row" },
                h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
                h("button", { class: "btn btn-primary", onClick: () => { const p = cf.inp.value.trim(); if (p) { closeDialog(); doRestore(p); } } }, t("susfs_restore_confirm"))
              )
            ));
          }
        }, t("susfs_restore_title"))
      )
    );

    const resetBtn = h("button", {
      class: "btn btn-danger-tonal",
      onClick: () => showConfirm(t("susfs_reset_confirm_title"), t("susfs_reset_confirm_msg"), async () => {
        setBusy(true); await exec(`${CTL} reset`); setBusy(false); await loadAll();
      })
    }, t("susfs_reset_confirm_title"));

    return [descCard(t("susfs_config_description"), t("susfs_config_description_text")), uField.wrap, btField.wrap, locCard, applyBtn, slotCard, cmdlineCard, backupCard, resetBtn];
  }

  function renderFeatureToggles() {
    const c = state.config;
    const canAuto = hasAutoStartConfig(c);
    return [
      h("div", { class: "note-card" }, t("config_status_explanation")),
      h("div", { class: "switch-group" },
        switchRow(t("susfs_enable_log_label"), t("susfs_log_config_description"), c.enable_log, async (v) => { c.enable_log = v; await saveConfig(true); render(); }),
        switchRow(t("susfs_autostart_title"), canAuto ? t("susfs_autostart_description") : t("susfs_autostart_requirement"), c.auto_start_enabled, async (v) => { c.auto_start_enabled = v; await saveConfig(false); render(); }, !(canAuto || c.auto_start_enabled)),
        switchRow(t("hide_bl_script"), t("hide_bl_script_description"), c.enable_hide_bl, async (v) => { c.enable_hide_bl = v; await saveConfig(false); render(); }),
        switchRow(t("cleanup_residue"), t("cleanup_residue_description"), c.enable_cleanup_residue, async (v) => { c.enable_cleanup_residue = v; await saveConfig(false); render(); }),
        switchRow(t("avc_log_spoofing"), t("avc_log_spoofing_description"), c.enable_avc_log_spoofing, async (v) => { c.enable_avc_log_spoofing = v; await saveConfig(true); render(); }),
        switchRow(
          t("susfs_hide_mounts_for_all_procs_label"),
          c.hide_sus_mounts_for_all_procs ? t("susfs_hide_mounts_for_all_procs_enabled_description") : t("susfs_hide_mounts_for_all_procs_disabled_description"),
          c.hide_sus_mounts_for_all_procs,
          async (v) => { c.hide_sus_mounts_for_all_procs = v; await saveConfig(true); render(); }
        ),
        switchRow(
          t("apatch_uid_mode_label"),
          c.apatch_uid_mode === "exclude" ? t("apatch_uid_mode_exclude") : t("apatch_uid_mode_non_su"),
          c.apatch_uid_mode === "exclude",
          async (v) => { c.apatch_uid_mode = v ? "exclude" : "non_su"; await saveConfig(true); render(); }
        )
      )
    ];
  }

  function renderSusPaths() {
    const items = state.config.sus_paths || [];
    const appGroups = new Map();
    const others = [];
    const re = /.*\/Android\/(?:data|obb)\/([^/]+)\/?/;
    items.forEach((p) => {
      const m = p.match(re);
      if (m) {
        const pkg = m[1];
        if (!appGroups.has(pkg)) appGroups.set(pkg, []);
        appGroups.get(pkg).push(p);
      } else others.push(p);
    });

    const out = [];
    if (appGroups.size > 0) {
      out.push(sectionHeader(t("app_paths_section"), "apps", appGroups.size));
      Array.from(appGroups.entries()).sort((a, b) => a[0].localeCompare(b[0])).forEach(([pkg, paths]) => {
        out.push(h("div", { class: "item-card" },
          svgIcon("apps", "item-icon"),
          h("div", { class: "item-main" },
            h("div", { class: "item-title" }, pkg),
            h("div", { class: "item-sub" }, paths.join("\n"))
          ),
          h("div", { class: "item-actions" },
            h("button", {
              class: "icon-btn sm danger", type: "button", title: t("delete"),
              onClick: async () => {
                const rm = new Set(paths);
                state.config.sus_paths = items.filter((x) => !rm.has(x));
                await saveConfig(true); render();
              }
            }, svgIcon("del"))
          )
        ));
      });
    }
    if (others.length > 0) {
      out.push(sectionHeader(t("other_paths_section"), "folder", others.length));
      others.sort().forEach((p) => {
        out.push(pathItemCard(p, "folder",
          () => showPathDialog(t("susfs_edit_sus_path"), t("susfs_path_label"), p, async (np) => {
            state.config.sus_paths = items.filter((x) => x !== p).concat(np); await saveConfig(true); render();
          }),
          async () => { state.config.sus_paths = items.filter((x) => x !== p); await saveConfig(true); render(); }
        ));
      });
    }
    if (!items.length) out.push(h("div", { class: "empty-card" }, t("susfs_no_paths_configured")));

    out.push(h("div", { class: "btn-col" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showPathDialog(t("susfs_add_sus_path"), t("susfs_path_label"), "", async (np) => {
          if (!items.includes(np)) state.config.sus_paths = items.concat(np);
          await saveConfig(true); render();
        })
      }, t("add_custom_path")),
      h("button", {
        class: "btn btn-surface",
        onClick: () => showAppPicker({
          title: t("susfs_add_app_path"), selectedSet: [],
          onDone: async (pkgs) => {
            const set = new Set(state.config.sus_paths);
            pkgs.forEach((pkg) => { set.add(`/sdcard/Android/data/${pkg}`); set.add(`/sdcard/Android/obb/${pkg}`); });
            state.config.sus_paths = Array.from(set);
            await saveConfig(true); render();
          }
        })
      }, t("susfs_add_app_path"))
    ));
    if (items.length) {
      out.push(h("button", {
        class: "btn btn-danger-tonal",
        onClick: () => showConfirm(t("susfs_reset_paths_title"), t("susfs_reset_paths_message"), async () => {
          state.config.sus_paths = []; await saveConfig(true); render();
        })
      }, t("susfs_reset_paths_title")));
    }
    return out;
  }

  function renderSimplePathTab({ items, fieldKey, descTitle, descText, descWarn, secTitle, iconName, addBtn, addTitle, editTitle, emptyKey, resetTitle, resetMsg }) {
    const out = [descCard(t(descTitle), t(descText), descWarn ? t(descWarn) : null)];
    if (!items.length) {
      out.push(h("div", { class: "empty-card" }, t(emptyKey)));
    } else {
      out.push(sectionHeader(t(secTitle), iconName, items.length));
      items.slice().sort().forEach((p) => {
        out.push(pathItemCard(p, iconName,
          () => showPathDialog(t(editTitle), t("susfs_path_label"), p, async (np) => {
            state.config[fieldKey] = items.filter((x) => x !== p).concat(np); await saveConfig(true); render();
          }, descWarn ? t(descWarn) : null),
          async () => { state.config[fieldKey] = items.filter((x) => x !== p); await saveConfig(true); render(); }
        ));
      });
    }
    out.push(h("div", { class: "btn-col" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showPathDialog(t(addTitle), t("susfs_path_label"), "", async (np) => {
          if (!items.includes(np)) state.config[fieldKey] = items.concat(np);
          await saveConfig(true); render();
        }, descWarn ? t(descWarn) : null)
      }, t(addBtn))
    ));
    if (items.length) {
      out.push(h("button", {
        class: "btn btn-danger-tonal",
        onClick: () => showConfirm(t(resetTitle), t(resetMsg), async () => {
          state.config[fieldKey] = []; await saveConfig(true); render();
        })
      }, t(resetTitle)));
    }
    return out;
  }

  function renderUidFilterTab({ fieldKey, titleKey, descKey, warnKey, appsKey, emptyKey, selectKey, clearKey, iconName }) {
    const list = state.config[fieldKey] || [];
    const out = [
      descCard(t(titleKey), t(descKey), t(warnKey)),
      sectionHeader(t(appsKey), iconName, list.length),
    ];
    if (!list.length) {
      out.push(h("div", { class: "empty-card" }, t(emptyKey)));
    } else {
      list.slice().sort().forEach((pkg) => {
        out.push(h("div", { class: "card", style: { padding: "12px 16px" } }, h("div", { class: "item-title" }, pkg)));
      });
    }
    out.push(h("div", { class: "btn-col" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showAppPicker({
          title: t(selectKey), selectedSet: list,
          onDone: async (pkgs) => { state.config[fieldKey] = pkgs; await saveConfig(false); render(); }
        })
      }, t(selectKey)),
      h("button", { class: "btn btn-surface", onClick: () => saveConfig(true) }, t("confirm"))
    ));
    if (list.length) {
      out.push(h("button", {
        class: "btn btn-danger-tonal",
        onClick: async () => { state.config[fieldKey] = []; await saveConfig(true); render(); }
      }, t(clearKey)));
    }
    return out;
  }

  function renderKstatTab() {
    const c = state.config;
    const out = [descCard(t("kstat_config_description_title"), [
      t("kstat_config_description_add_statically"),
      t("kstat_config_description_add"),
      t("kstat_config_description_update"),
      t("kstat_config_description_update_full_clone")
    ].join("\n"))];

    if (c.kstat_configs.length) {
      out.push(sectionHeader(t("static_kstat_config"), "settings", c.kstat_configs.length));
      c.kstat_configs.forEach((line) => {
        const parts = line.split("|");
        out.push(h("div", { class: "item-card" },
          svgIcon("settings", "item-icon"),
          h("div", { class: "item-main" },
            h("div", { class: "item-title" }, parts[0] || line),
            h("div", { class: "item-sub" }, `ino=${parts[1] || "default"} · size=${parts[4] || "default"}`)
          ),
          h("div", { class: "item-actions" },
            h("button", { class: "icon-btn sm", title: t("edit"), onClick: () => showKstatStaticDialog(line, async (nl) => { c.kstat_configs = c.kstat_configs.filter((x) => x !== line).concat(nl); await saveConfig(true); render(); }) }, svgIcon("edit")),
            h("button", { class: "icon-btn sm danger", title: t("delete"), onClick: async () => { c.kstat_configs = c.kstat_configs.filter((x) => x !== line); await saveConfig(true); render(); } }, svgIcon("del"))
          )
        ));
      });
    }
    if (c.add_kstat_paths.length) {
      out.push(sectionHeader(t("kstat_path_management"), "folder", c.add_kstat_paths.length));
      c.add_kstat_paths.forEach((p) => {
        out.push(h("div", { class: "item-card" },
          svgIcon("folder", "item-icon"),
          h("div", { class: "item-main" }, h("div", { class: "item-title" }, p)),
          h("div", { class: "item-actions" },
            h("button", {
              class: "icon-btn sm", title: t("update"),
              onClick: async () => { setBusy(true); const r = await exec(`${CTL} kstat-update ${shQuote(p)}`); setBusy(false); toast(r.errno === 0 ? t("susfs_applied_ok") : t("susfs_command_failed")); }
            }, svgIcon("sync")),
            h("button", { class: "icon-btn sm danger", title: t("delete"), onClick: async () => { c.add_kstat_paths = c.add_kstat_paths.filter((x) => x !== p); await saveConfig(true); render(); } }, svgIcon("del"))
          )
        ));
      });
    }
    if (!c.kstat_configs.length && !c.add_kstat_paths.length) {
      out.push(h("div", { class: "empty-card" }, t("no_kstat_config_message")));
    }
    out.push(h("div", { class: "btn-col" },
      h("button", {
        class: "btn btn-primary",
        onClick: () => showPathDialog(t("add_kstat_path_title"), t("susfs_path_label"), "", async (p) => {
          if (!c.add_kstat_paths.includes(p)) c.add_kstat_paths = c.add_kstat_paths.concat(p);
          await saveConfig(true); render();
        })
      }, t("add_kstat_path_title")),
      h("button", {
        class: "btn btn-surface",
        onClick: () => showKstatStaticDialog("", async (nl) => {
          c.kstat_configs = c.kstat_configs.concat(nl); await saveConfig(true); render();
        })
      }, t("add_kstat_statically_title"))
    ));
    if (c.kstat_configs.length || c.add_kstat_paths.length) {
      out.push(h("button", {
        class: "btn btn-danger-tonal",
        onClick: () => showConfirm(t("reset_kstat_config_title"), t("reset_kstat_config_message"), async () => {
          c.kstat_configs = []; c.add_kstat_paths = []; await saveConfig(true); render();
        })
      }, t("reset_kstat_config_title")));
    }
    return out;
  }

  function renderEnabledFeatures() {
    const rt = state.runtime;
    const active = new Set(rt.enabledFeatures || []);
    const count = ALL_FEATURES.filter((f) => active.has(f)).length;
    const variant = rt.variant === "NON-GKI" ? "Non-GKI" : (rt.variant || t("susfs_runtime_unknown"));

    const out = [
      h("div", { class: "card" },
        h("div", { class: "card-title", style: { marginBottom: "10px" } }, "SuSFS"),
        h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_version")), h("span", { class: "kv-v" }, rt.version || t("susfs_runtime_unknown"))),
        h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_variant")), h("span", { class: "kv-v" }, variant)),
        h("div", { class: "kv-row" }, h("span", { class: "kv-k" }, t("susfs_runtime_implementation")), h("span", { class: "kv-v" }, rt.implementation || "KPM"))
      ),
      h("div", { class: "card" },
        h("div", { class: "card-title" }, t("susfs_tab_enabled_features")),
        h("p", { class: "card-desc", style: { marginTop: "4px" } }, t("susfs_features_summary", count, ALL_FEATURES.length))
      )
    ];

    ALL_FEATURES.forEach((f) => {
      const on = active.has(f);
      const isLog = f === "CONFIG_KSU_SUSFS_ENABLE_LOG";
      out.push(h("div", {
        class: `item-card${isLog ? " clickable" : ""}`,
        onClick: isLog ? () => {
          let tmp = state.config.enable_log;
          openDialog(h("div", { style: { display: "flex", flexDirection: "column", gap: "12px" } },
            h("h2", { class: "dialog-title" }, t("susfs_log_config_title")),
            h("p", { class: "card-desc" }, t("susfs_log_config_description")),
            h("div", { class: "card flush" }, switchRow(t("susfs_enable_log_label"), "", tmp, (v) => { tmp = v; })),
            h("div", { class: "btn-row" },
              h("button", { class: "btn btn-surface", onClick: closeDialog }, t("cancel")),
              h("button", { class: "btn btn-primary", onClick: async () => { closeDialog(); state.config.enable_log = tmp; await saveConfig(true); render(); } }, t("susfs_apply"))
            )
          ));
        } : null
      },
        h("div", { class: "item-main" },
          h("div", { class: "item-title" }, f),
          isLog ? h("div", { class: "item-sub" }, t("susfs_feature_configurable")) : null
        ),
        h("span", { class: `feat-chip ${on ? "on" : "off"}` }, on ? t("susfs_feature_enabled") : t("susfs_feature_disabled"))
      ));
    });

    return out;
  }

  function render() {
    document.documentElement.dataset.theme = state.theme;
    document.getElementById("app-title").textContent = t("extension_susfs_title");
    document.getElementById("tab-dropdown-title").textContent = t("susfs_config_title");
    const curTab = TABS.find((x) => x.id === state.tab) || TABS[0];
    document.getElementById("tab-dropdown-val").textContent = t(curTab.key);

    const errEl = document.getElementById("kpm-error");
    errEl.style.display = state.runtime.loaded ? "none" : "block";
    errEl.textContent = t("susfs_kpm_not_loaded");

    const root = document.getElementById("tab-content");
    let nodes = [];
    switch (state.tab) {
      case "basic_settings": nodes = renderBasicSettings(); break;
      case "feature_toggles": nodes = renderFeatureToggles(); break;
      case "sus_paths": nodes = renderSusPaths(); break;
      case "sus_path_uid_filter":
        nodes = renderUidFilterTab({
          fieldKey: "sus_path_uid_filter", titleKey: "susfs_sus_path_uid_filter",
          descKey: "susfs_sus_path_uid_filter_description", warnKey: "susfs_sus_path_uid_filter_warning",
          appsKey: "susfs_sus_path_uid_filter_apps", emptyKey: "susfs_sus_path_uid_filter_empty",
          selectKey: "susfs_sus_path_uid_filter_select", clearKey: "susfs_sus_path_uid_filter_clear", iconName: "voff"
        }); break;
      case "sus_loop_paths":
        nodes = renderSimplePathTab({
          items: state.config.sus_loop_paths, fieldKey: "sus_loop_paths",
          descTitle: "sus_loop_paths_description_title", descText: "sus_loop_paths_description_text",
          descWarn: "susfs_loop_path_restriction_warning", secTitle: "loop_paths_section", iconName: "loop",
          addBtn: "add_loop_path", addTitle: "susfs_add_sus_loop_path", editTitle: "susfs_edit_sus_loop_path",
          emptyKey: "susfs_no_loop_paths_configured", resetTitle: "susfs_reset_loop_paths_title", resetMsg: "susfs_reset_loop_paths_message"
        }); break;
      case "sus_maps":
        nodes = renderSimplePathTab({
          items: state.config.sus_maps, fieldKey: "sus_maps",
          descTitle: "sus_maps_description_title", descText: "sus_maps_description_text",
          descWarn: null, secTitle: "sus_maps_section", iconName: "layers",
          addBtn: "susfs_add_sus_map", addTitle: "susfs_add_sus_map", editTitle: "susfs_edit_sus_map",
          emptyKey: "susfs_no_sus_maps_configured", resetTitle: "susfs_reset_sus_maps_title", resetMsg: "susfs_reset_sus_maps_message"
        }); break;
      case "kstat_config": nodes = renderKstatTab(); break;
      case "priority_uid_filter":
        nodes = renderUidFilterTab({
          fieldKey: "priority_uid_filter", titleKey: "susfs_priority_uid_filter",
          descKey: "susfs_priority_uid_filter_description", warnKey: "susfs_priority_uid_filter_warning",
          appsKey: "susfs_priority_uid_filter_apps", emptyKey: "susfs_priority_uid_filter_empty",
          selectKey: "susfs_priority_uid_filter_select", clearKey: "susfs_priority_uid_filter_clear", iconName: "security"
        }); break;
      case "enabled_features": nodes = renderEnabledFeatures(); break;
    }
    root.replaceChildren(...nodes);
  }

  document.addEventListener("DOMContentLoaded", () => {
    document.getElementById("tab-dropdown-btn").addEventListener("click", () => {
      openPopup(TABS.map((tb) => ({
        label: t(tb.key),
        selected: tb.id === state.tab,
        onClick: () => { state.tab = tb.id; render(); }
      })));
    });
    document.getElementById("btn-menu").addEventListener("click", () => {
      openPopup([
        { label: t("menu_theme_miuix"), selected: state.theme === "miuix", onClick: () => { state.theme = "miuix"; localStorage.setItem("susfs_theme", "miuix"); render(); } },
        { label: t("menu_theme_material"), selected: state.theme === "material", onClick: () => { state.theme = "material"; localStorage.setItem("susfs_theme", "material"); render(); } },
        { label: `${t("menu_lang")}: English`, selected: state.lang === "en", onClick: () => { state.lang = "en"; localStorage.setItem("susfs_lang", "en"); render(); } },
        { label: `${t("menu_lang")}: Tiếng Việt`, selected: state.lang === "vi", onClick: () => { state.lang = "vi"; localStorage.setItem("susfs_lang", "vi"); render(); } },
        { label: t("refresh"), selected: false, onClick: loadAll },
      ]);
    });
    document.getElementById("popup-backdrop").addEventListener("click", (e) => { if (e.target.id === "popup-backdrop") closePopup(); });
    document.getElementById("dialog-backdrop").addEventListener("click", (e) => { if (e.target.id === "dialog-backdrop") closeDialog(); });
    loadAll();
  });
})();
