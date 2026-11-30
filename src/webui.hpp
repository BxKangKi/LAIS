// ==============================================================================
// LAIS (Local AI Studio) v3.8.5 - Embedded Local Studio WebUI (Chunked for MSVC)
// SPDX-License-Identifier: MIT
// ==============================================================================
#pragma once

#include <string>
#include <string_view>

namespace lais {

inline const std::string& get_webui_html() {
    static const std::string html = []() {
        static constexpr std::string_view kChunks[] = {
            R"LAIS_HTML(<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect x='4' y='4' width='56' height='56' rx='14' fill='%230d1220' stroke='%2338bdf8' stroke-width='3'/%3E%3Crect x='18' y='14' width='10' height='35' rx='3' fill='%2338bdf8'/%3E%3Crect x='18' y='39' width='30' height='10' rx='3' fill='%236366f1'/%3E%3Cpolygon points='43,14 51,22 43,30 35,22' fill='%2322d3ee'/%3E%3C/svg%3E">
<title>LAIS</title>
<style>
  :root, html[data-theme="dark"] {
    --bg: #0b0f19;
    --panel: #111827;
    --panel-alt: #0f172a;
    --sidebar: #0d1322;
    --border: #1f2937;
    --input-bg: #0b0f19;
    --input-border: #374151;
    --text: #f3f4f6;
    --text-strong: #ffffff;
    --muted: #9ca3af;
    --faint: #6b7280;
    --accent: #3b82f6;
    --user-msg-bg: #1e3a8a;
    --user-msg-border: #2563eb;
    --user-msg-text: #f8fafc;
    --think-bg: rgba(15, 23, 42, 0.55);
    --think-border: rgba(148, 163, 184, 0.22);
    --think-text: #94a3b8;
    --high: #8b5cf6;
    --eco: #10b981;
    --warn: #f59e0b;
    --danger: #ef4444;
    --shadow: rgba(0, 0, 0, 0.5);
  }
  html[data-theme="light"] {
    --bg: #f8fafc;
    --panel: #ffffff;
    --panel-alt: #f1f5f9;
    --sidebar: #f1f5f9;
    --border: #e2e8f0;
    --input-bg: #ffffff;
    --input-border: #cbd5e1;
    --text: #1e293b;
    --text-strong: #0f172a;
    --muted: #475569;
    --faint: #64748b;
    --accent: #2563eb;
    --user-msg-bg: #dbeafe;
    --user-msg-border: #93c5fd;
    --user-msg-text: #1e3a8a;
    --think-bg: #f8fafc;
    --think-border: #cbd5e1;
    --think-text: #64748b;
    --high: #7c3aed;
    --eco: #059669;
    --warn: #d97706;
    --danger: #dc2626;
    --shadow: rgba(15, 23, 42, 0.12);
  }
  * { box-sizing: border-box; }
  body {
    margin: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
    background: var(--bg); color: var(--text); display: flex; flex-direction: column; height: 100vh; overflow: hidden;
    transition: background 0.18s ease, color 0.18s ease;
  }
  header {
    background: var(--panel); border-bottom: 1px solid var(--border);
    padding: 10px 18px; display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 12px;
  }
  .brand { display: flex; align-items: center; gap: 10px; font-weight: 700; font-size: 1.02rem; color: var(--text-strong); }
  .badge {
    font-size: 0.74rem; padding: 3px 9px; border-radius: 999px; font-weight: 600;
    background: rgba(59, 130, 246, 0.16); color: var(--accent); border: 1px solid rgba(59, 130, 246, 0.35);
  }
  .meters { display: flex; align-items: center; gap: 12px; flex-wrap: wrap; font-size: 0.8rem; }
  .meter-box { display: flex; flex-direction: column; gap: 3px; min-width: 165px; }
  .bar-bg { width: 100%; height: 6px; background: var(--border); border-radius: 4px; overflow: hidden; }
  .bar-fill { height: 100%; background: var(--eco); transition: width 0.25s ease; }
  .controls {
    background: var(--panel-alt); border-bottom: 1px solid var(--border);
    padding: 9px 18px; display: flex; flex-wrap: wrap; gap: 12px; align-items: center; font-size: 0.83rem;
  }
  select, button, input[type="text"], input[type="password"], input[type="number"] {
    background: var(--input-bg); color: var(--text); border: 1px solid var(--input-border);
    border-radius: 6px; padding: 6px 10px; font-size: 0.83rem;
  }
  button { cursor: pointer; transition: opacity 0.15s ease, transform 0.1s ease; }
  button:hover { opacity: 0.92; }
  button:disabled { cursor: wait; opacity: 0.65; }
  .generation-active .chat-item { pointer-events: none; opacity: 0.65; }
  button.primary { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; }
  button.secondary { background: var(--panel-alt); border-color: var(--input-border); color: var(--text); font-weight: 500; }
  button.danger { background: #7f1d1d; border-color: #991b1b; color: #fecaca; }
  label.toggle { display: inline-flex; align-items: center; gap: 6px; cursor: pointer; user-select: none; }
  /* Safety / Uncensored Pill Toggle */
  .safety-pill {
    display: inline-flex; align-items: center; gap: 7px; padding: 4px 11px; border-radius: 999px;
    font-size: 0.8rem; font-weight: 700; cursor: pointer; user-select: none;
    transition: all 0.15s ease;
  }
  .safety-pill.safe {
    background: rgba(16, 185, 129, 0.16); color: var(--eco); border: 1px solid rgba(16, 185, 129, 0.45);
  }
  .safety-pill.uncensored {
    background: rgba(245, 158, 11, 0.18); color: var(--warn); border: 1px solid rgba(245, 158, 11, 0.5);
  }
  .workspace { flex: 1; display: flex; min-height: 0; position: relative; }
  aside.sidebar {
    width: 265px; background: var(--sidebar); border-right: 1px solid var(--border);
    display: flex; flex-direction: column; min-height: 0;
  }
  .sidebar-header {
    padding: 12px; border-bottom: 1px solid var(--border); display: flex; justify-content: space-between; align-items: center; gap: 8px;
  }
  .chat-list { flex: 1; overflow-y: auto; padding: 8px; display: flex; flex-direction: column; gap: 4px; }
  .chat-item {
    display: flex; align-items: center; justify-content: space-between; gap: 6px;
    padding: 8px 10px; border-radius: 7px; font-size: 0.83rem; cursor: pointer;
    color: var(--text); border: 1px solid transparent;
  }
  .chat-item:hover { background: rgba(59, 130, 246, 0.08); }
  .chat-item.active { background: rgba(59, 130, 246, 0.16); border-color: rgba(59, 130, 246, 0.45); font-weight: 600; }
  .chat-title { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .chat-del {
    background: transparent; border: none; color: var(--muted); font-size: 0.85rem; padding: 2px 5px; border-radius: 4px;
  }
  .chat-del:hover { color: var(--danger); background: rgba(239, 68, 68, 0.15); }
  .chat-pane { flex: 1; display: flex; flex-direction: column; min-width: 0; min-height: 0; position: relative; }
  main { flex: 1; overflow-y: auto; padding: 18px 22px; display: flex; flex-direction: column; gap: 14px; }
  .msg { max-width: 900px; padding: 14px 16px; border-radius: 10px; line-height: 1.6; word-break: break-word; }
  .msg.user {
    align-self: flex-end; background: var(--user-msg-bg); border: 1px solid var(--user-msg-border);
    color: var(--user-msg-text); min-width: 240px;
  }
  .msg.assistant { align-self: flex-start; background: var(--panel); border: 1px solid var(--border); width: 100%; }
  .route-tag {
    display: inline-block; font-size: 0.72rem; padding: 2px 8px; border-radius: 4px;
    margin-bottom: 8px; background: rgba(139, 92, 246, 0.16); color: var(--high); border: 1px solid rgba(139, 92, 246, 0.35);
    font-weight: 600;
  }
  .attach-badge {
    display: inline-flex; align-items: center; gap: 6px; font-size: 0.76rem;
    padding: 3px 9px; border-radius: 6px; background: rgba(16, 185, 129, 0.16);
    border: 1px solid rgba(16, 185, 129, 0.4); color: var(--eco); margin-bottom: 6px;
  }
  /* Collapsible, faint Thinking Process block (Hidden by default) */
  details.think-box {
    margin: 4px 0 12px 0; padding: 7px 11px; border-radius: 7px;
    background: var(--think-bg); border: 1px dashed var(--think-border);
    color: var(--think-text); font-size: 0.82rem; opacity: 0.82;
  }
  details.think-box summary {
    cursor: pointer; user-select: none; font-weight: 500; color: var(--faint);
    outline: none; list-style: none; display: flex; align-items: center; gap: 6px;
  }
  details.think-box summary::-webkit-details-marker { display: none; }
  details.think-box summary::before {
    content: "▸"; display: inline-block; transition: transform 0.15s ease; font-size: 0.85rem;
  }
  details.think-box[open] summary::before { transform: rotate(90deg); }
  .think-content {
    margin-top: 8px; padding-top: 8px; border-top: 1px solid var(--think-border);
    white-space: pre-wrap; color: var(--think-text); font-size: 0.81rem; line-height: 1.5;
  }
  /* Prominent, high-clarity Final Output */
  .final-output {
    white-space: pre-wrap; color: var(--text-strong); font-size: 0.96rem; line-height: 1.62; font-weight: 450;
  }
  .msg img, .msg video { max-width: 100%; border-radius: 8px; margin-top: 10px; border: 1px solid var(--border); display: block; }
  .action-bar {
    margin-top: 11px; padding-top: 8px; border-top: 1px solid rgba(148, 163, 184, 0.15);
    display: flex; flex-wrap: wrap; gap: 8px; align-items: center;
  }
  .act-btn, .dl-link {
    display: inline-flex; align-items: center; gap: 5px; padding: 4px 10px;
    border-radius: 6px; font-size: 0.76rem; font-weight: 600; text-decoration: none;
    background: var(--panel-alt); color: var(--muted); border: 1px solid var(--input-border);
    cursor: pointer;
  }
  .act-btn:hover { color: var(--text-strong); border-color: var(--accent); }
  .dl-link {
    background: rgba(16, 185, 129, 0.15); color: var(--eco); border-color: rgba(16, 185, 129, 0.4);
  }
  .dl-link:hover { background: rgba(16, 185, 129, 0.25); }
  footer {
    background: var(--panel); border-top: 1px solid var(--border);
    padding: 10px 18px; display: flex; flex-direction: column; gap: 8px;
  }
  .attachment-strip { display: none; align-items: center; gap: 8px; flex-wrap: wrap; }
  .attachment-chip {
    display: inline-flex; align-items: center; gap: 8px; padding: 4px 10px;
    border-radius: 999px; font-size: 0.78rem; background: var(--panel-alt); border: 1px solid var(--accent); color: var(--accent);
  }
  .attachment-chip button {
    background: transparent; border: none; color: var(--danger); font-weight: 700; padding: 0 4px; cursor: pointer;
  }
  .composer-row { display: flex; gap: 10px; align-items: flex-end; }
  textarea {
    flex: 1; background: var(--input-bg); color: var(--text-strong); border: 1px solid var(--input-border);
    border-radius: 8px; padding: 10px 12px; font-size: 0.94rem; resize: vertical; min-height: 52px; max-height: 180px;
  }
  .drop-overlay {
    display: none; position: fixed; inset: 0; z-index: 900;
    background: rgba(15, 23, 42, 0.84); border: 3px dashed var(--accent);
    align-items: center; justify-content: center; flex-direction: column; gap: 10px;
    color: #93c5fd; font-size: 1.25rem; font-weight: 700; pointer-events: none;
  }
  .drop-overlay.active { display: flex; }
  .modal-backdrop {
    display: none; position: fixed; inset: 0; z-index: 1000;
    background: rgba(11, 15, 25, 0.82); backdrop-filter: blur(4px);
    align-items: center; justify-content: center; padding: 16px;
  }
  .modal-backdrop.active { display: flex; }
  .modal-card {
    background: var(--panel); border: 1px solid var(--border); border-radius: 12px;
    width: 100%; max-width: 450px; padding: 22px 24px; box-shadow: 0 18px 40px var(--shadow);
    display: flex; flex-direction: column; gap: 13px;
  }
  .modal-card h2 { margin: 0; font-size: 1.12rem; color: var(--text-strong); }
  .modal-sub { font-size: 0.82rem; color: var(--muted); line-height: 1.45; }
  .form-field { display: flex; flex-direction: column; gap: 5px; font-size: 0.82rem; }
  .form-field label { font-weight: 600; color: var(--text); }
  .form-field input { width: 100%; padding: 8px 10px; font-size: 0.9rem; }
  .notice-box {
    padding: 9px 12px; border-radius: 7px; font-size: 0.8rem; line-height: 1.45;
)LAIS_HTML",
            R"LAIS_HTML(    background: rgba(245, 158, 11, 0.14); border: 1px solid rgba(245, 158, 11, 0.4); color: var(--warn);
  }
  .err-box {
    display: none; padding: 8px 11px; border-radius: 6px; font-size: 0.8rem;
    background: rgba(239, 68, 68, 0.15); border: 1px solid rgba(239, 68, 68, 0.4); color: var(--danger);
  }
  .ok-box {
    display: none; padding: 8px 11px; border-radius: 6px; font-size: 0.8rem;
    background: rgba(16, 185, 129, 0.15); border: 1px solid rgba(16, 185, 129, 0.4); color: var(--eco);
  }

  .models-card { max-width: 820px; width: 94vw; max-height: 86vh; display: flex; flex-direction: column; gap: 10px; }
  .model-summary-bar { display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 8px; padding: 8px 10px; border-radius: 8px; background: var(--panel-alt); border: 1px solid var(--border); font-size: 0.82rem; color: var(--muted); }
  .model-filters { display: flex; flex-wrap: wrap; gap: 6px; }
  .model-chip { padding: 4px 10px; border-radius: 999px; font-size: 0.78rem; border: 1px solid var(--border); background: var(--panel-alt); color: var(--text); cursor: pointer; }
  .model-chip.active { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; }
  .model-dl-banner { display: none; flex-direction: column; gap: 6px; padding: 10px 12px; border-radius: 8px; background: rgba(59, 130, 246, 0.12); border: 1px solid rgba(59, 130, 246, 0.4); font-size: 0.82rem; }
  .model-dl-banner.active { display: flex; }
  .model-dl-bar-bg { height: 7px; border-radius: 999px; background: rgba(148, 163, 184, 0.22); overflow: hidden; }
  .model-dl-bar-fill { height: 100%; width: 0%; background: linear-gradient(90deg, #38bdf8, #6366f1); transition: width 0.25s ease; }
  .model-list { overflow-y: auto; display: flex; flex-direction: column; gap: 8px; padding-right: 4px; max-height: 52vh; }
  .model-row { display: flex; align-items: center; justify-content: space-between; gap: 12px; padding: 10px 12px; border-radius: 8px; background: var(--panel-alt); border: 1px solid var(--border); }
  .model-info { display: flex; flex-direction: column; gap: 3px; min-width: 0; flex: 1; }
  .model-title { font-weight: 600; font-size: 0.88rem; color: var(--text-strong); display: flex; flex-wrap: wrap; align-items: center; gap: 6px; }
  .model-meta { font-size: 0.77rem; color: var(--muted); word-break: break-all; }
  .model-tag { font-size: 0.7rem; padding: 1px 6px; border-radius: 999px; border: 1px solid var(--border); color: var(--muted); }
  .model-tag.ok { background: rgba(16, 185, 129, 0.15); border-color: rgba(16, 185, 129, 0.45); color: #34d399; }
  .model-tag.unc { background: rgba(245, 158, 11, 0.14); border-color: rgba(245, 158, 11, 0.45); color: #fbbf24; }
  .model-tag.std { background: rgba(56, 189, 248, 0.14); border-color: rgba(56, 189, 248, 0.4); color: #38bdf8; }
  .model-tag.uni { background: rgba(168, 85, 247, 0.16); border-color: rgba(168, 85, 247, 0.45); color: #c084fc; }
  .model-actions { display: flex; gap: 6px; flex-shrink: 0; }
  .model-chk { width: 16px; height: 16px; accent-color: var(--accent); cursor: pointer; flex-shrink: 0; }
</style>
</head>
<body>
<div class="drop-overlay" id="dropOverlay">
  <div><span data-i18n="drop.title">Drop a file here to attach it</span></div>
  <div style="font-size:0.9rem;color:#cbd5e1;font-weight:400;"><span data-i18n="drop.help">Attach images for visual analysis or text/code files as prompt context.</span></div>
</div>

<!-- Settings Modal (Local-Only, No Login) -->
<div class="modal-backdrop" id="settingsModal">
  <div class="modal-card" style="max-width:440px;">
    <div style="display:flex;justify-content:space-between;align-items:center;">
      <h2 id="settingsModalTitle"><span data-i18n="settings.title">⚙️ Settings</span></h2>
      <button class="secondary" id="settingsCloseBtn" onclick="closeSettingsModal()" style="padding:3px 9px;">✕</button>
    </div>

    <div class="form-field">
      <label><span data-i18n="settings.theme">Appearance</span></label>
      <div style="display:flex;gap:8px;">
        <button type="button" class="secondary" style="flex:1;" onclick="setTheme('dark')"><span data-i18n="theme.dark_mode">🌙 Dark mode</span></button>
        <button type="button" class="secondary" style="flex:1;" onclick="setTheme('light')"><span data-i18n="theme.light_mode">☀️ Light mode</span></button>
      </div>
    </div>

    <div class="form-field">
      <label><span data-i18n="settings.models">Model mode</span></label>
      <div style="display:flex;gap:8px;">
        <button type="button" class="secondary" style="flex:1;" onclick="setUncensoredMode(false)"><span data-i18n="mode.standard">🛡️ Standard</span></button>
        <button type="button" class="secondary" style="flex:1;" onclick="setUncensoredMode(true)"><span data-i18n="mode.uncensored">🔓 Uncensored</span></button>
      </div>
    </div>
  </div>
</div>

<!-- Model Manager & Downloader Modal -->
<div class="modal-backdrop" id="modelsModal">
  <div class="modal-card models-card">
    <div style="display:flex;justify-content:space-between;align-items:center;gap:10px;">
      <h2><span data-i18n="models.title">📦 Model Manager</span></h2>
      <div style="display:flex;gap:6px;align-items:center;">
        <button type="button" class="secondary" onclick="openModelsFolder()" style="padding:4px 10px;font-size:0.8rem;"><span data-i18n="models.open_folder">📂 Open folder</span></button>
        <button type="button" class="secondary" onclick="refreshModelsCatalog()" style="padding:4px 10px;font-size:0.8rem;"><span data-i18n="models.refresh">↻ Refresh</span></button>
        <button type="button" class="secondary" onclick="closeModelsModal()" style="padding:3px 9px;">✕</button>
      </div>
    </div>

    <div class="model-summary-bar">
      <span id="modelsSummaryText">Loading catalog...</span>
      <div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;">
        <label style="display:inline-flex;align-items:center;gap:5px;cursor:pointer;font-size:0.78rem;color:var(--text);">
          <input type="checkbox" id="selectAllModelsChk" class="model-chk" onchange="toggleSelectAllVisibleModels(this.checked)">
          <span data-i18n="models.select_all">Select all</span>
        </label>
        <button type="button" class="primary" id="installSelectedBtn" onclick="startSelectedModelsInstall()" disabled style="padding:4px 10px;font-size:0.78rem;"><span data-i18n="models.install_selected">⬇ Install Selected</span></button>
        <button type="button" class="secondary" id="installAllBtn" onclick="startInstallAllModels()" style="padding:4px 10px;font-size:0.78rem;"><span data-i18n="models.install_all">⬇ Install All</span></button>
      </div>
    </div>

    <div class="model-dl-banner" id="modelDownloadBanner">
      <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;">
        <strong id="modelDlTitle">Downloading...</strong>
        <button type="button" class="danger" onclick="cancelModelInstall()" style="padding:3px 9px;font-size:0.76rem;"><span data-i18n="models.cancel">■ Cancel</span></button>
      </div>
      <div class="model-dl-bar-bg"><div class="model-dl-bar-fill" id="modelDlBar"></div></div>
      <div id="modelDlMeta" style="font-size:0.76rem;color:var(--muted);"></div>
    </div>

    <div class="model-filters" id="modelFilterBar">
      <button type="button" class="model-chip active" data-filter="all" onclick="setModelFilter('all')">All</button>
      <button type="button" class="model-chip" data-filter="installed" onclick="setModelFilter('installed')">Installed</button>
      <button type="button" class="model-chip" data-filter="llm" onclick="setModelFilter('llm')">Chat / LLM</button>
      <button type="button" class="model-chip" data-filter="coder" onclick="setModelFilter('coder')">Coder</button>
      <button type="button" class="model-chip" data-filter="image" onclick="setModelFilter('image')">Image</button>
      <button type="button" class="model-chip" data-filter="video" onclick="setModelFilter('video')">Video</button>
      <button type="button" class="model-chip" data-filter="music" onclick="setModelFilter('music')">Music</button>
      <button type="button" class="model-chip" data-filter="standard" onclick="setModelFilter('standard')">Standard</button>
      <button type="button" class="model-chip" data-filter="uncensored" onclick="setModelFilter('uncensored')">Uncensored</button>
      <button type="button" class="model-chip" data-filter="universal" onclick="setModelFilter('universal')">Universal</button>
    </div>

    <div class="model-list" id="modelsList"></div>
  </div>
</div>

<header>
  <div class="brand">
    <svg width="20" height="20" viewBox="0 0 64 64" style="vertical-align:middle;margin-right:6px;"><rect x="4" y="4" width="56" height="56" rx="14" fill="#0d1220" stroke="#38bdf8" stroke-width="3"/><rect x="18" y="14" width="10" height="35" rx="3" fill="#38bdf8"/><rect x="18" y="39" width="30" height="10" rx="3" fill="#6366f1"/><polygon points="43,14 51,22 43,30 35,22" fill="#22d3ee"/></svg><span>LAIS v3.8 • Local AI Studio</span>
    <span class="badge" id="activeModelBadge"><span data-i18n="status.idle">Idle</span></span>
  </div>
  <div class="meters">
    <select class="ui-language-select" aria-label="Interface language" data-i18n-aria-label="language.label" onchange="changeUiLanguage(this.value)"><option value="en-us">English</option><option value="ko-kr">한국어</option></select>
    <div class="meter-box">
      <div style="display:flex;justify-content:space-between;"><span><span data-i18n="status.vram">GPU memory (16 GB)</span></span><span id="vramText">-- / -- MB</span></div>
      <div class="bar-bg"><div class="bar-fill" id="vramBar" style="width:10%"></div></div>
    </div>
    <div class="meter-box">
      <div style="display:flex;justify-content:space-between;"><span><span data-i18n="status.dram">System memory (32 GB)</span></span><span id="dramText">-- / -- MB</span></div>
      <div class="bar-bg"><div class="bar-fill" id="dramBar" style="width:10%"></div></div>
    </div>
    <button class="secondary" id="themeBtn" onclick="toggleTheme()" title="Switch light / dark appearance" data-i18n-title="theme.toggle"><span data-i18n="theme.light">☀️ Light</span></button>
    <button class="secondary" id="modelsBtn" onclick="openModelsModal()" title="Manage & download local AI models" data-i18n-title="models.tooltip"><span data-i18n="models.open">📦 Models</span></button>
    <button class="secondary" onclick="openSettingsModal()" title="Open settings" data-i18n-title="settings.tooltip"><span data-i18n="settings.open">⚙️ Settings</span></button>
    <button class="danger" onclick="purgeMemory()"><span data-i18n="memory.release">Release memory</span></button>
  </div>
</header>

<div class="controls">
  <label><span data-i18n="task.label">Task:</span>
    <select id="taskMode">
      <option value="chat" data-i18n="task.chat">Chat / reasoning</option>
      <option value="coder" data-i18n="task.coder">Coding</option>
      <option value="image" data-i18n="task.image">Image generation</option>
      <option value="video" data-i18n="task.video">Video generation</option>
      <option value="music" data-i18n="task.music">Music / vocals</option>
    </select>
  </label>

  <label class="safety-pill safe" id="safetyPillLabel" title="Select separate standard or uncensored model pipelines." data-i18n-title="mode.tooltip">
)LAIS_HTML",
            R"LAIS_HTML(    <input type="checkbox" id="uncensoredToggle" onchange="onUncensoredCheckboxChange()" style="margin:0;">
    <span id="safetyPillText"><span data-i18n="mode.standard">🛡️ Standard</span></span>
  </label>

  <label class="toggle" title="Enable the model’s reasoning mode." data-i18n-title="reasoning.tooltip">
    <input type="checkbox" id="reasoningToggle">
    <strong><span data-i18n="reasoning.label">Reasoning</span></strong>
  </label>

  <label><span data-i18n="tier.label">Quality:</span>
    <select id="tierSelect">
      <option value="auto" data-i18n="tier.auto">Auto (quality within available VRAM)</option>
      <option value="high" data-i18n="tier.high">High (Eco fallback if needed)</option>
      <option value="eco" data-i18n="tier.eco">Eco (lower VRAM use)</option>
    </select>
  </label>

  <label class="toggle">
    <input type="checkbox" id="webSearchToggle">
    <span><span data-i18n="search.label">Web search</span></span>
  </label>

  <label><span data-i18n="attachment.label">Attachment:</span>
    <input type="file" id="fileInput" style="display:none;"><button type="button" class="secondary" onclick="document.getElementById('fileInput').click()" data-i18n="attachment.choose">Choose file</button>
  </label>
</div>

<div class="workspace">
  <aside class="sidebar">
    <div class="sidebar-header">
      <strong style="font-size:0.85rem;"><span data-i18n="chats.title">Saved conversations</span></strong>
      <button class="primary" id="newChatButton" onclick="startNewChat()" style="padding:4px 9px;font-size:0.78rem;"><span data-i18n="chats.new">+ New conversation</span></button>
    </div>
    <div class="chat-list" id="chatList"></div>
  </aside>

  <div class="chat-pane">
    <main id="chatStream"></main>

    <footer>
      <div class="attachment-strip" id="attachmentStrip">
        <span class="attachment-chip">
          <span id="attachmentLabel">Attached: file</span>
          <button type="button" onclick="clearAttachment()" title="Remove attachment" data-i18n-title="attachment.remove">&times;</button>
        </span>
      </div>
      <div class="composer-row">
        <textarea id="promptInput" placeholder="Write in any language or drop a file. Enter sends; Shift+Enter adds a line." data-i18n-placeholder="prompt.placeholder"></textarea>
        <button id="sendButton" type="button" class="primary" onclick="handleSendButton()" style="height:52px;padding:0 22px;" aria-label="Send" data-i18n-aria-label="prompt.send"><span id="sendButtonLabel" data-i18n="prompt.send">Send</span></button>
      </div>
    </footer>
  </div>
</div>

<script>
// In-process native IPC bridge (Windows WebView2 & Ubuntu WebKitGTK) — zero HTTP server.
(function() {
  const hasWinBridge = !!(window.chrome && window.chrome.webview && window.chrome.webview.postMessage);
  const hasGtkBridge = !!(window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.lais);
  if (!hasWinBridge && !hasGtkBridge) return;

  const pending = new Map();
  let nextId = 1;

  window.__laisOnBridgeResponse = function(msg) {
    if (typeof msg === 'string') {
      try { msg = JSON.parse(msg); } catch { return; }
    }
    if (!msg || !pending.has(msg.id)) return;
    const entry = pending.get(msg.id);
    pending.delete(msg.id);
    const status = msg.status || 200;
    const bodyText = typeof msg.body === 'string' ? msg.body : JSON.stringify(msg.body ?? {});
    entry.resolve({
      ok: status >= 200 && status < 300,
      status: status,
      headers: { get: (k) => k && k.toLowerCase() === 'content-type' ? (msg.content_type || 'application/json') : null },
      text: async () => bodyText,
      json: async () => JSON.parse(bodyText || '{}')
    });
  };

  if (hasWinBridge) {
    window.chrome.webview.addEventListener('message', (ev) => window.__laisOnBridgeResponse(ev.data));
  }

  const origFetch = window.fetch ? window.fetch.bind(window) : null;
  window.fetch = function(input, init) {
    const url = typeof input === 'string' ? input : (input && input.url ? input.url : '');
    let path = url;
    try {
      const u = new URL(url, window.location.href);
      path = u.pathname + u.search;
    } catch {}
    if (path.startsWith('/api/') || path.startsWith('/v1/') || path === '/health') {
      const id = String(nextId++);
      const method = (init && init.method ? init.method : 'GET').toUpperCase();
      const body = (init && typeof init.body === 'string') ? init.body : '';
      const payload = JSON.stringify({ id, method, path, body });
      return new Promise((resolve) => {
        pending.set(id, { resolve });
        if (hasWinBridge) window.chrome.webview.postMessage(payload);
        else window.webkit.messageHandlers.lais.postMessage(payload);
      });
    }
    return origFetch ? origFetch(input, init) : Promise.reject(new Error('Unsupported fetch target'));
  };
})();
// Language bundles affect interface strings only; never mutate model prompts or messages.
const FALLBACK_UI_EN = {"drop.title":"Drop a file here to attach it","drop.help":"Attach images for visual analysis or text/code files as prompt context.","settings.title":"⚙️ Settings","settings.theme":"Appearance","theme.dark_mode":"🌙 Dark mode","theme.light_mode":"☀️ Light mode","settings.models":"Model mode","mode.standard":"🛡️ Standard","mode.uncensored":"🔓 Uncensored","status.idle":"Idle","status.vram":"GPU memory (16 GB)","status.dram":"System memory (32 GB)","theme.light":"☀️ Light","settings.open":"⚙️ Settings","memory.release":"Release memory","task.label":"Task:","task.chat":"Chat / reasoning","task.coder":"Coding","task.image":"Image generation","task.video":"Video generation","task.music":"Music / vocals","reasoning.label":"Reasoning","tier.label":"Quality:","tier.auto":"Auto (quality within available VRAM)","tier.high":"High (Eco fallback if needed)","tier.eco":"Eco (lower VRAM use)","search.label":"Web search","attachment.label":"Attachment:","chats.title":"Saved conversations","chats.new":"+ New conversation","prompt.send":"Send","prompt.placeholder":"Write in any language or drop a file. Enter sends; Shift+Enter adds a line.","theme.toggle":"Switch light / dark appearance","settings.tooltip":"Open settings","mode.tooltip":"Select separate standard or uncensored model pipelines.","reasoning.tooltip":"Enable the model’s reasoning mode.","attachment.remove":"Remove attachment","language.label":"Interface language","attachment.choose":"Choose file","app.title":"LAIS · Local AI Studio","theme.dark":"🌙 Dark","welcome.title":"LAIS · Separate model modes · Multilingual","welcome.models":"Choose a standard or uncensored pipeline. Each mode keeps its own model assignments; it does not fall back to the other mode.","welcome.language":"Interface language changes only the interface. You can continue to write to the models in any supported language.","welcome.tools":"Attach images or files, inspect reasoning, copy results or branch a conversation.","copy.done":"✓ Copied","copy.prompt":"📋 Copy prompt","copy.result":"📋 Copy result","attachment.image":"Image: {name}","attachment.file":"File: {name}","attachment.badge":"Attached: {name}","chats.empty":"No saved conversations yet.","chats.count":"{title} ({count} messages)","chats.delete":"Delete conversation","thinking.show":"💭 Show reasoning","branch.here":"🌿 Branch here","branch.tooltip":"Create a new conversation from this message","branch.edit":"✏️ Edit and branch","branch.edit_tooltip":"Start a branch before this prompt and edit it","download.file":"⬇ Download ({name})","prompt.analyze_file":"Please analyze the attached file.","prompt.analyze_image":"Describe and analyze this image.","prompt.attached":"[Attached: {name}]","request.pending":"Selecting a model and generating a response…","request.empty":"No response returned.","request.failed":"Request failed: {error}","status.routing":"Preparing","status.error":"Error","prompt.stop":"■ Stop generating","prompt.stopping":"Stopping…","prompt.stop_tooltip":"Stop the current generation","request.stopping":"Stopping generation…","request.stopped":"Generation stopped.","request.stop_failed":"Could not stop generation: {error}. Please try again.","models.open":"📦 Models","models.tooltip":"Download and manage local AI models","models.title":"📦 Model Manager","models.open_folder":"📂 Open folder","models.refresh":"↻ Refresh","models.cancel":"■ Cancel","models.download":"⬇ Download","models.delete":"🗑 Delete","models.installed":"Installed","models.not_installed":"Not installed","models.downloading":"Downloading…","models.summary":"{installed} / {total} installed · {disk} GB on disk","models.confirm_delete":"Delete installed model '{name}' from disk?","models.select_all":"Select all","models.install_selected":"⬇ Install Selected","models.install_selected_n":"⬇ Install Selected ({count} · ~{gb} GB)","models.install_all":"⬇ Install All","models.confirm_install_all":"Download all {count} remaining model(s) (~{gb} GB)?","models.safety_standard":"Standard","models.safety_uncensored":"Uncensored","models.safety_universal":"Universal"};
const GENERATION_UI_KO = {"prompt.stop":"■ 생성 중지","prompt.stopping":"중지 중…","prompt.stop_tooltip":"현재 생성 작업 중지","request.stopping":"생성 작업을 중지하고 있습니다…","request.stopped":"생성을 중지했습니다.","request.stop_failed":"생성 중지 실패: {error}. 다시 시도해 주세요."};
let uiStrings = {...FALLBACK_UI_EN};
let currentUiLanguage = 'en-us';
let languageRequestId = 0;
function tUi(key, values = {}) {
  const template = uiStrings[key] || FALLBACK_UI_EN[key] || key;
  return template.replace(/\{([a-zA-Z_][a-zA-Z0-9_]*)\}/g, (whole, name) =>
    Object.prototype.hasOwnProperty.call(values, name) ? String(values[name]) : whole);
}
function applyUiLanguage() {
  document.documentElement.lang = currentUiLanguage === 'ko-kr' ? 'ko-KR' : 'en-US';
  document.title = tUi('app.title');
  document.querySelectorAll('[data-i18n]').forEach(el => {
    let values = {};
    try { values = JSON.parse(el.dataset.i18nVars || '{}'); } catch (_) {}
    el.textContent = tUi(el.dataset.i18n, values);
  });
  for (const attr of ['placeholder', 'title', 'aria-label']) {
    document.querySelectorAll('[data-i18n-' + attr + ']').forEach(el =>
      el.setAttribute(attr, tUi(el.getAttribute('data-i18n-' + attr))));
  }
  document.querySelectorAll('.ui-language-select').forEach(el => { el.value = currentUiLanguage; });
  setTheme(document.documentElement.getAttribute('data-theme') || 'dark');
  setUncensoredMode(document.getElementById('uncensoredToggle').checked);
  updateAttachmentUI();
}
async function changeUiLanguage(code) {
  code = code === 'ko-kr' ? 'ko-kr' : 'en-us';
  const requestId = ++languageRequestId;
  let bundle;
  try {
    const response = await fetch('/api/locales/' + code, {cache:'no-store'});
    if (!response.ok) throw new Error('Language bundle unavailable');
    bundle = await response.json();
    if (!bundle || typeof bundle !== 'object' || Array.isArray(bundle)) throw new Error('Invalid language bundle');
  } catch (error) {
    console.warn(error);
    code = 'en-us'; bundle = FALLBACK_UI_EN;
  }
  if (requestId !== languageRequestId) return;
  uiStrings = {...FALLBACK_UI_EN, ...(code === 'ko-kr' ? GENERATION_UI_KO : {})};
  for (const [key, value] of Object.entries(bundle)) if (typeof value === 'string') uiStrings[key] = value;
  currentUiLanguage = code;
  try { localStorage.setItem('lais_ui_language', code); } catch (_) {}
  setCookie('lais_ui_language', code, 365);
  applyUiLanguage();
}
)LAIS_HTML",
            R"LAIS_HTML(async function initializeUiLanguage() {
  let saved;
  try { saved = localStorage.getItem('lais_ui_language'); } catch (_) {}
  saved = saved || getCookie('lais_ui_language');
  const selected = saved || ((navigator.language || '').toLowerCase().startsWith('ko') ? 'ko-kr' : 'en-us');
  await changeUiLanguage(selected);
}

// ==============================================================================
// 1. Cookie, Theme (Dark/White) & Content Filter (Safe/Uncensored) Management
// ==============================================================================
function setCookie(name, value, days) {
  let expires = "";
  if (days) {
    const d = new Date();
    d.setTime(d.getTime() + (days * 24 * 60 * 60 * 1000));
    expires = "; expires=" + d.toUTCString();
  }
  document.cookie = name + "=" + encodeURIComponent(value || "") + expires + "; path=/; SameSite=Lax";
}

function getCookie(name) {
  const eq = name + "=";
  const parts = document.cookie.split(';');
  for (let p of parts) {
    p = p.trim();
    if (p.indexOf(eq) === 0) return decodeURIComponent(p.substring(eq.length));
  }
  return "";
}

function setTheme(theme) {
  const t = (theme === 'light') ? 'light' : 'dark';
  document.documentElement.setAttribute('data-theme', t);
  setCookie('lais_theme', t, 365);
  const btn = document.getElementById('themeBtn');
  if (btn) btn.textContent = (t === 'dark') ? tUi('theme.light') : tUi('theme.dark');
}

function toggleTheme() {
  const cur = document.documentElement.getAttribute('data-theme') || 'dark';
  setTheme(cur === 'dark' ? 'light' : 'dark');
}

function setUncensoredMode(isUncensored) {
  const cb = document.getElementById('uncensoredToggle');
  const pill = document.getElementById('safetyPillLabel');
  const txt = document.getElementById('safetyPillText');
  const unc = !!isUncensored;
  if (cb) cb.checked = unc;
  if (pill) {
    pill.className = unc ? 'safety-pill uncensored' : 'safety-pill safe';
  }
  if (txt) {
    txt.textContent = unc ? tUi('mode.uncensored') : tUi('mode.standard');
  }
  setCookie('lais_uncensored', unc ? '1' : '0', 365);
}

function onUncensoredCheckboxChange() {
  const cb = document.getElementById('uncensoredToggle');
  setUncensoredMode(cb && cb.checked);
}

(function initBrowserPreferencesFromCookies() {
  const savedTheme = getCookie('lais_theme');
  setTheme(savedTheme === 'light' ? 'light' : 'dark');
  const savedUnc = getCookie('lais_uncensored');
  setUncensoredMode(savedUnc === '1');
})();

// ==============================================================================
// 2. Settings & Model Manager Workflow (Local-Only, No Login)
// ==============================================================================
function openSettingsModal() {
  document.getElementById('settingsModal').classList.add('active');
}

function closeSettingsModal() {
  document.getElementById('settingsModal').classList.remove('active');
}

let cachedModelsData = null;
let currentModelFilter = 'all';
let modelsPollTimer = null;
const selectedModelKeys = new Set();

function openModelsModal() {
  document.getElementById('modelsModal').classList.add('active');
  refreshModelsCatalog();
  if (!modelsPollTimer) {
    modelsPollTimer = setInterval(refreshModelsCatalog, 1500);
  }
}

function closeModelsModal() {
  document.getElementById('modelsModal').classList.remove('active');
  if (modelsPollTimer && !(cachedModelsData && cachedModelsData.active_download && cachedModelsData.active_download.running)) {
    clearInterval(modelsPollTimer);
    modelsPollTimer = null;
  }
}

function setModelFilter(filter) {
  currentModelFilter = filter;
  document.querySelectorAll('#modelFilterBar .model-chip').forEach(btn => {
    btn.classList.toggle('active', btn.dataset.filter === filter);
  });
  renderModelsList();
}

async function refreshModelsCatalog() {
  try {
    const r = await fetch('/api/models');
    if (!r.ok) return;
    cachedModelsData = await r.json();
    renderModelsList();
    const modalOpen = document.getElementById('modelsModal').classList.contains('active');
    const dlRunning = cachedModelsData.active_download && cachedModelsData.active_download.running;
    if (!modalOpen && !dlRunning && modelsPollTimer) {
      clearInterval(modelsPollTimer);
      modelsPollTimer = null;
    }
  } catch (e) {}
}

function renderModelsList() {
  if (!cachedModelsData) return;
  const d = cachedModelsData;
  const sumEl = document.getElementById('modelsSummaryText');
  if (sumEl) {
    sumEl.textContent = tUi('models.summary', {
      installed: String(d.installed_count || 0),
      total: String(d.total_count || 0),
      disk: Number(d.disk_used_gb || 0).toFixed(2)
    });
  }

  const dl = d.active_download || {};
  const banner = document.getElementById('modelDownloadBanner');
  if (banner) {
    if (dl.running) {
      banner.classList.add('active');
      document.getElementById('modelDlTitle').textContent =
        `${tUi('models.downloading')} ${dl.current_key || dl.selector || ''} (${dl.completed_files || 0}/${dl.total_files || 1})`;
      const pct = Math.max(2, Math.min(100, Number(dl.progress_pct || 0)));
      document.getElementById('modelDlBar').style.width = pct + '%';
      const dlMb = Number(dl.downloaded_mb || 0).toFixed(0);
      const expMb = Number(dl.expected_mb || 0).toFixed(0);
      document.getElementById('modelDlMeta').textContent =
        `${dl.current_filename || ''} · ${dlMb} MB / ~${expMb} MB (${pct}%)`;
    } else {
      banner.classList.remove('active');
    }
  }

  const listEl = document.getElementById('modelsList');
  if (!listEl) return;
  const items = (d.models || []).filter(m => {
    if (currentModelFilter === 'all') return true;
    if (currentModelFilter === 'installed') return !!m.installed;
    if (currentModelFilter === 'standard' || currentModelFilter === 'uncensored' || currentModelFilter === 'universal') return m.safety === currentModelFilter;
    return (m.category || '').toLowerCase() === currentModelFilter;
  });

  // Drop any keys that became installed
  for (const m of (d.models || [])) {
    if (m.installed) selectedModelKeys.delete(m.key);
  }
  updateSelectedInstallButton();

  const selectableVisible = items.filter(m => !m.installed);
  const selAllChk = document.getElementById('selectAllModelsChk');
  if (selAllChk) {
    selAllChk.disabled = selectableVisible.length === 0 || !!dl.running;
    selAllChk.checked = selectableVisible.length > 0 && selectableVisible.every(m => selectedModelKeys.has(m.key));
  }
  const installAllBtn = document.getElementById('installAllBtn');
  if (installAllBtn) {
    const remaining = (d.models || []).filter(m => !m.installed).length;
    installAllBtn.disabled = remaining === 0 || !!dl.running;
  }

  listEl.innerHTML = '';
  for (const m of items) {
    const row = document.createElement('div');
    row.className = 'model-row';

    const chk = document.createElement('input');
    chk.type = 'checkbox';
    chk.className = 'model-chk';
    chk.checked = m.installed ? true : selectedModelKeys.has(m.key);
    chk.disabled = !!m.installed || !!dl.running;
    chk.onchange = () => {
      if (chk.checked) selectedModelKeys.add(m.key);
      else selectedModelKeys.delete(m.key);
      updateSelectedInstallButton();
      const sChk = document.getElementById('selectAllModelsChk');
      if (sChk) {
        sChk.checked = selectableVisible.length > 0 && selectableVisible.every(x => selectedModelKeys.has(x.key));
      }
    };
    row.appendChild(chk);

    const info = document.createElement('div');
    info.className = 'model-info';

    const title = document.createElement('div');
    title.className = 'model-title';
    const keySpan = document.createElement('span');
    keySpan.textContent = m.key;
    title.appendChild(keySpan);

    const catTag = document.createElement('span');
    catTag.className = 'model-tag';
    catTag.textContent = (m.category || 'other').toUpperCase();
    title.appendChild(catTag);

    const safTag = document.createElement('span');
    if (m.safety === 'universal') {
      safTag.className = 'model-tag uni';
      safTag.textContent = tUi('models.safety_universal');
    } else if (m.safety === 'uncensored') {
      safTag.className = 'model-tag unc';
      safTag.textContent = tUi('models.safety_uncensored');
    } else {
      safTag.className = 'model-tag std';
      safTag.textContent = tUi('models.safety_standard');
    }
    title.appendChild(safTag);

    if (m.installed) {
      const okTag = document.createElement('span');
      okTag.className = 'model-tag ok';
      okTag.textContent = `✓ ${tUi('models.installed')} (${(Number(m.size_mb || 0) / 1024).toFixed(2)} GB)`;
      title.appendChild(okTag);
    } else if (m.downloading) {
      const dlTag = document.createElement('span');
      dlTag.className = 'model-tag std';
      dlTag.textContent = `${tUi('models.downloading')} ${m.progress_pct || 0}%`;
      title.appendChild(dlTag);
    }

    const meta = document.createElement('div');
    meta.className = 'model-meta';
    const tiersTxt = (m.tiers || []).join(', ');
    meta.textContent = `${m.filename} · ~${Number(m.approx_gb || 0).toFixed(2)} GB` + (tiersTxt ? ` · [${tiersTxt}]` : '');

    info.appendChild(title);
    info.appendChild(meta);

    const actions = document.createElement('div');
    actions.className = 'model-actions';

    if (m.installed) {
      const delBtn = document.createElement('button');
      delBtn.type = 'button';
      delBtn.className = 'danger';
      delBtn.style.cssText = 'padding:5px 10px;font-size:0.78rem;';
      delBtn.textContent = tUi('models.delete');
      delBtn.disabled = !!dl.running;
      delBtn.onclick = () => uninstallModel(m.key);
      actions.appendChild(delBtn);
    } else {
      const dlBtn = document.createElement('button');
      dlBtn.type = 'button';
      dlBtn.className = 'primary';
      dlBtn.style.cssText = 'padding:5px 10px;font-size:0.78rem;';
      dlBtn.textContent = m.downloading ? `${m.progress_pct || 0}%` : tUi('models.download');
      dlBtn.disabled = !!dl.running;
      dlBtn.onclick = () => startModelInstall(m.key);
      actions.appendChild(dlBtn);
    }

    row.appendChild(info);
    row.appendChild(actions);
    listEl.appendChild(row);
  }
}

function updateSelectedInstallButton() {
  const btn = document.getElementById('installSelectedBtn');
  if (!btn) return;
  const dlRunning = !!(cachedModelsData && cachedModelsData.active_download && cachedModelsData.active_download.running);
  const models = (cachedModelsData && cachedModelsData.models) || [];
  let count = 0;
  let totalGb = 0;
  for (const m of models) {
    if (!m.installed && selectedModelKeys.has(m.key)) {
      count++;
      totalGb += Number(m.approx_gb || 0);
    }
  }
  btn.disabled = count === 0 || dlRunning;
  btn.textContent = count > 0
    ? tUi('models.install_selected_n', { count: String(count), gb: totalGb.toFixed(1) })
    : tUi('models.install_selected');
}

function toggleSelectAllVisibleModels(checked) {
  if (!cachedModelsData) return;
  const items = (cachedModelsData.models || []).filter(m => {
    if (m.installed) return false;
    if (currentModelFilter === 'all') return true;
    if (currentModelFilter === 'installed') return false;
    if (currentModelFilter === 'standard' || currentModelFilter === 'uncensored' || currentModelFilter === 'universal') return m.safety === currentModelFilter;
    return (m.category || '').toLowerCase() === currentModelFilter;
)LAIS_HTML",
            R"LAIS_HTML(  });
  for (const m of items) {
    if (checked) selectedModelKeys.add(m.key);
    else selectedModelKeys.delete(m.key);
  }
  renderModelsList();
}

async function startModelInstall(selector, keys) {
  try {
    const payload = (keys && keys.length > 0) ? { keys } : { selector };
    const r = await fetch('/api/models/install', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload)
    });
    const d = await r.json();
    if (!d.ok && d.error) alert(d.error);
    if (!modelsPollTimer) {
      modelsPollTimer = setInterval(refreshModelsCatalog, 1500);
    }
    await refreshModelsCatalog();
  } catch (e) {
    alert(String(e));
  }
}

async function startSelectedModelsInstall() {
  const keys = Array.from(selectedModelKeys);
  if (keys.length === 0) return;
  selectedModelKeys.clear();
  await startModelInstall('', keys);
}

async function startInstallAllModels() {
  if (!cachedModelsData) return;
  const remaining = (cachedModelsData.models || []).filter(m => !m.installed);
  if (remaining.length === 0) return;
  const totalGb = remaining.reduce((acc, m) => acc + Number(m.approx_gb || 0), 0);
  if (!confirm(tUi('models.confirm_install_all', { count: String(remaining.length), gb: totalGb.toFixed(1) }))) return;
  selectedModelKeys.clear();
  await startModelInstall('all');
}

async function cancelModelInstall() {
  try {
    await fetch('/api/models/cancel', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });
    await refreshModelsCatalog();
  } catch (e) {}
}

async function uninstallModel(key) {
  if (!confirm(tUi('models.confirm_delete', { name: key }))) return;
  try {
    await fetch('/api/models/uninstall', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ selector: key })
    });
    await refreshModelsCatalog();
    await refreshStats();
  } catch (e) {
    alert(String(e));
  }
}

async function openModelsFolder() {
  try {
    await fetch('/api/models/open-folder', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });
  } catch (e) {}
}

// ==============================================================================
// 4. Chat Session, Branching, Copy & <think> Separation Logic
// ==============================================================================
let currentChatId = "";
let activeGeneration = null;
let attachedImageBase64 = "";
let attachedTextContent = "";
let attachedFileName = "";

function showWelcomeBanner() {
  const stream = document.getElementById('chatStream');
  stream.innerHTML = '';
  const div = document.createElement('div');
  div.id = 'welcomeBanner'; div.className = 'msg assistant';
  for (const key of ['welcome.title', 'welcome.models', 'welcome.language', 'welcome.tools']) {
    const p = document.createElement('p'); p.dataset.i18n = key; p.textContent = tUi(key); div.appendChild(p);
  }
  stream.appendChild(div);
}

// Client-side safeguard: strips any <think>...</think> or stray HTML thinking tags from text
function separateThinkingClientSide(rawText, explicitThinking) {
  let thinking = (explicitThinking || "").trim();
  let text = rawText || "";

  const extractRegex = /<think>([\s\S]*?)<\/think>/gi;
  let match;
  while ((match = extractRegex.exec(text)) !== null) {
    const chunk = (match[1] || "").trim();
    if (chunk && thinking.indexOf(chunk) === -1) {
      thinking = thinking ? (thinking + "\n\n" + chunk) : chunk;
    }
  }
  text = text.replace(/<think>[\s\S]*?<\/think>/gi, "");

  const openIdx = text.toLowerCase().indexOf("<think>");
  if (openIdx !== -1) {
    const chunk = text.substring(openIdx + 7).trim();
    if (chunk && thinking.indexOf(chunk) === -1) {
      thinking = thinking ? (thinking + "\n\n" + chunk) : chunk;
    }
    text = text.substring(0, openIdx);
  }
  const closeIdx = text.toLowerCase().indexOf("</think>");
  if (closeIdx !== -1) {
    const before = text.substring(0, closeIdx).trim();
    if (before && thinking.indexOf(before) === -1) {
      thinking = thinking ? (thinking + "\n\n" + before) : before;
    }
    text = text.substring(closeIdx + 8);
  }

  text = text.replace(/<\/?think>/gi, "").replace(/<\/?answer>/gi, "").trim();
  thinking = thinking.replace(/<\/?think>/gi, "").replace(/<\/?answer>/gi, "").trim();
  if (!text && thinking) text = thinking;
  return { thinking, cleanText: text };
}

async function copyTextWithFeedback(btnEl, textToCopy, defaultLabel) {
  try {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      await navigator.clipboard.writeText(textToCopy);
    } else {
      const ta = document.createElement('textarea');
      ta.value = textToCopy;
      document.body.appendChild(ta);
      ta.select();
      document.execCommand('copy');
      ta.remove();
    }
    btnEl.textContent = tUi('copy.done');
    setTimeout(() => { btnEl.textContent = tUi(defaultLabel); }, 1600);
  } catch (e) {}
}

async function branchConversationAt(msgIndex, prefillPromptText) {
  if (activeGeneration || !currentChatId) return;
  try {
    const r = await fetch('/api/chats/branch', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        source_chat_id: currentChatId,
        message_index: msgIndex
      })
    });
    const d = await r.json();
    if (d.ok && d.id) {
      await openChatSession(d.id);
      if (prefillPromptText) {
        const inp = document.getElementById('promptInput');
        inp.value = prefillPromptText;
        inp.focus();
      }
    }
  } catch (e) {}
}

function updateAttachmentUI() {
  const strip = document.getElementById('attachmentStrip');
  const label = document.getElementById('attachmentLabel');
  if (attachedFileName) {
    strip.style.display = 'flex';
    label.textContent = tUi(attachedImageBase64 ? 'attachment.image' : 'attachment.file', {name:attachedFileName});
  } else {
    strip.style.display = 'none';
    label.textContent = '';
  }
}

function clearAttachment() {
  attachedImageBase64 = "";
  attachedTextContent = "";
  attachedFileName = "";
  document.getElementById('fileInput').value = "";
  updateAttachmentUI();
}

function handleSelectedFile(file) {
  if (!file) { clearAttachment(); return; }
  attachedFileName = file.name;
  attachedImageBase64 = "";
  attachedTextContent = "";
  if (file.type && file.type.startsWith('image/')) {
    const reader = new FileReader();
    reader.onload = () => {
      attachedImageBase64 = reader.result;
      updateAttachmentUI();
    };
    reader.readAsDataURL(file);
  } else {
    const reader = new FileReader();
    reader.onload = () => {
      attachedTextContent = reader.result || "";
      updateAttachmentUI();
    };
    reader.readAsText(file);
  }
}

document.getElementById('fileInput').addEventListener('change', function(e) {
  handleSelectedFile(e.target.files[0]);
});

let dragDepth = 0;
const dropOverlay = document.getElementById('dropOverlay');
window.addEventListener('dragenter', function(e) {
  e.preventDefault();
  dragDepth++;
  dropOverlay.classList.add('active');
});
window.addEventListener('dragover', function(e) {
  e.preventDefault();
});
window.addEventListener('dragleave', function(e) {
  e.preventDefault();
  dragDepth = Math.max(0, dragDepth - 1);
  if (dragDepth === 0) dropOverlay.classList.remove('active');
});
window.addEventListener('drop', function(e) {
  e.preventDefault();
  dragDepth = 0;
  dropOverlay.classList.remove('active');
  if (e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files.length > 0) {
    handleSelectedFile(e.dataTransfer.files[0]);
  }
});

document.getElementById('promptInput').addEventListener('keydown', function(e) {
  if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) { e.preventDefault(); sendPrompt(); }
});

async function refreshStats() {
  try {
    const r = await fetch('/api/system-stats');
    if (r.status === 401) return;
    const d = await r.json();
    document.getElementById('vramText').textContent = `${d.vram_used_mb} / ${d.vram_total_mb} MB (${d.vram_used_pct}%)`;
    document.getElementById('dramText').textContent = `${d.dram_used_mb} / ${d.dram_total_mb} MB (${d.dram_used_pct}%)`;
    document.getElementById('vramBar').style.width = `${Math.min(100, d.vram_used_pct)}%`;
    document.getElementById('dramBar').style.width = `${Math.min(100, d.dram_used_pct)}%`;
    document.getElementById('vramBar').style.background = d.vram_used_pct > 82 ? '#ef4444' : '#10b981';
    document.getElementById('dramBar').style.background = d.dram_used_pct > 80 ? '#f59e0b' : '#3b82f6';
    const badge = document.getElementById('activeModelBadge');
    const idle = !d.active_llm || d.active_llm.startsWith('None (');
    if (idle) badge.dataset.i18n = 'status.idle'; else delete badge.dataset.i18n;
    badge.textContent = idle ? tUi('status.idle') : d.active_llm;
  } catch (e) {}
}

async function purgeMemory() {
  await fetch('/api/purge-memory', { method: 'POST' });
  await refreshStats();
}

async function loadChatList() {
  try {
    const r = await fetch('/api/chats');
    if (r.status === 401) return;
    const d = await r.json();
    const list = document.getElementById('chatList');
    list.innerHTML = '';
    if (!d.chats || d.chats.length === 0) {
      const empty = document.createElement('div');
      empty.style.cssText = 'color:var(--faint);font-size:0.78rem;padding:8px;';
      empty.dataset.i18n = 'chats.empty'; empty.textContent = tUi('chats.empty');
      list.appendChild(empty);
      return;
    }
    for (const c of d.chats) {
      const item = document.createElement('div');
      item.className = 'chat-item' + (c.id === currentChatId ? ' active' : '');
      item.onclick = () => openChatSession(c.id);

      const title = document.createElement('div');
      title.className = 'chat-title';
      title.textContent = (c.parent_chat_id ? '🌿 ' : '') + (c.title || c.id);
      title.title = tUi('chats.count', {title:c.title || c.id, count:c.message_count || 0});
      item.appendChild(title);

      const del = document.createElement('button');
      del.className = 'chat-del';
      del.innerHTML = '&#128465;';
      del.title = tUi('chats.delete');
      del.onclick = async (ev) => {
        ev.stopPropagation();
        if (activeGeneration) return;
        await fetch('/api/chats/' + encodeURIComponent(c.id), { method: 'DELETE' });
        if (currentChatId === c.id) startNewChat();
        else await loadChatList();
      };
      item.appendChild(del);
      list.appendChild(item);
    }
  } catch (e) {}
}

function startNewChat() {
  if (activeGeneration) return;
  currentChatId = "";
  showWelcomeBanner();
  loadChatList();
}

async function openChatSession(id, fromGeneration = false) {
  if (activeGeneration && !fromGeneration) return;
  try {
    const r = await fetch('/api/chats/' + encodeURIComponent(id));
    const d = await r.json();
    if (!d.ok) return;
    currentChatId = d.id;
    const stream = document.getElementById('chatStream');
    stream.innerHTML = '';
    if (d.messages && d.messages.length > 0) {
      d.messages.forEach((m, idx) => {
        appendMessage(
          m.role || 'assistant',
          m.content || '',
          m.thinking || '',
          m.selected_tier || '',
          m.routing_reason || '',
          m.media_url || '',
          m.download_url || '',
          m.kind || '',
          m.attached_name || '',
          idx
)LAIS_HTML",
            R"LAIS_HTML(        );
      });
    } else {
      showWelcomeBanner();
    }
    await loadChatList();
  } catch (e) {}
}

function appendMessage(role, text, thinkingText, tier, reason, mediaUrl, downloadUrl, kind, attachedName, msgIndex) {
  const stream = document.getElementById('chatStream');
  const div = document.createElement('div');
  div.className = 'msg ' + role;

  if (tier) {
    const tag = document.createElement('div');
    tag.className = 'route-tag';
    tag.textContent = tier === 'ROUTING' ? tUi('status.routing') : (reason ? `${tier} • ${reason}` : tier);
    if (tier === 'ROUTING') tag.dataset.i18n = 'status.routing';
    div.appendChild(tag);
  }
  if (attachedName) {
    const att = document.createElement('div');
    att.className = 'attach-badge';
    att.dataset.i18n = 'attachment.badge'; att.dataset.i18nVars = JSON.stringify({name:attachedName});
    att.textContent = tUi('attachment.badge', {name:attachedName});
    div.appendChild(att);
  }

  const parsed = (role === 'assistant')
    ? separateThinkingClientSide(text, thinkingText)
    : { thinking: "", cleanText: text };

  if (role === 'assistant' && parsed.thinking) {
    const details = document.createElement('details');
    details.className = 'think-box';
    const summary = document.createElement('summary');
    summary.dataset.i18n = 'thinking.show';
    summary.textContent = tUi('thinking.show');
    details.appendChild(summary);
    const thinkBody = document.createElement('div');
    thinkBody.className = 'think-content';
    thinkBody.textContent = parsed.thinking;
    details.appendChild(thinkBody);
    div.appendChild(details);
  }

  const body = document.createElement('div');
  body.className = (role === 'assistant') ? 'final-output' : '';
  body.textContent = parsed.cleanText;
  div.appendChild(body);

  if (mediaUrl) {
    if (kind === 'image') {
      const img = document.createElement('img');
      img.src = mediaUrl;
      div.appendChild(img);
    } else if (kind === 'video') {
      const vid = document.createElement('video');
      vid.src = mediaUrl; vid.controls = true; vid.autoplay = true; vid.loop = true;
      div.appendChild(vid);
    } else if (kind === 'audio') {
      const aud = document.createElement('audio');
      aud.src = mediaUrl; aud.controls = true; aud.style.marginTop = '10px'; aud.style.width = '100%';
      div.appendChild(aud);
    }
  }

  if (tier !== 'ROUTING') {
    const bar = document.createElement('div');
    bar.className = 'action-bar';

    const copyBtn = document.createElement('button');
    copyBtn.type = 'button';
    copyBtn.className = 'act-btn';
    const copyLabel = (role === 'user') ? 'copy.prompt' : 'copy.result';
    copyBtn.dataset.i18n = copyLabel;
    copyBtn.textContent = tUi(copyLabel);
    copyBtn.onclick = () => copyTextWithFeedback(copyBtn, parsed.cleanText, copyLabel);
    bar.appendChild(copyBtn);

    if (typeof msgIndex === 'number' && msgIndex >= 0) {
      const branchBtn = document.createElement('button');
      branchBtn.type = 'button';
      branchBtn.className = 'act-btn';
      branchBtn.dataset.i18n = 'branch.here';
    branchBtn.textContent = tUi('branch.here');
      branchBtn.dataset.i18nTitle = 'branch.tooltip';
    branchBtn.title = tUi('branch.tooltip');
      branchBtn.onclick = () => branchConversationAt(msgIndex, '');
      bar.appendChild(branchBtn);

      if (role === 'user') {
        const editBranchBtn = document.createElement('button');
        editBranchBtn.type = 'button';
        editBranchBtn.className = 'act-btn';
        editBranchBtn.dataset.i18n = 'branch.edit';
    editBranchBtn.textContent = tUi('branch.edit');
        editBranchBtn.dataset.i18nTitle = 'branch.edit_tooltip';
    editBranchBtn.title = tUi('branch.edit_tooltip');
        editBranchBtn.onclick = () => {
          if (msgIndex > 0) branchConversationAt(msgIndex - 1, parsed.cleanText);
          else {
            startNewChat();
            const inp = document.getElementById('promptInput');
            inp.value = parsed.cleanText;
            inp.focus();
          }
        };
        bar.appendChild(editBranchBtn);
      }
    }

    const dlTarget = downloadUrl || (mediaUrl ? (mediaUrl + '?download=1') : '');
    if (role === 'assistant' && dlTarget) {
      const a = document.createElement('a');
      a.className = 'dl-link';
      a.href = dlTarget;
      const cleanName = dlTarget.split('?')[0].split('/').pop() || 'output';
      a.setAttribute('download', cleanName);
      a.dataset.i18n = 'download.file'; a.dataset.i18nVars = JSON.stringify({name:cleanName});
      a.textContent = tUi('download.file', {name:cleanName});
      bar.appendChild(a);
    }

    div.appendChild(bar);
  }

  stream.appendChild(div);
  stream.scrollTop = stream.scrollHeight;
  return div;
}

function updateGenerationControls() {
  const active = activeGeneration;
  const key = !active ? 'prompt.send' : active.stopping ? 'prompt.stopping' : 'prompt.stop';
  const button = document.getElementById('sendButton');
  const label = document.getElementById('sendButtonLabel');
  label.dataset.i18n = key;
  label.textContent = tUi(key);
  button.dataset.i18nAriaLabel = key;
  button.setAttribute('aria-label', tUi(key));
  button.classList.toggle('primary', !active);
  button.classList.toggle('danger', !!active);
  button.disabled = !!(active && active.stopping);
  if (active) {
    button.dataset.i18nTitle = 'prompt.stop_tooltip';
    button.title = tUi('prompt.stop_tooltip');
  } else {
    delete button.dataset.i18nTitle;
    button.removeAttribute('title');
  }
  document.getElementById('newChatButton').disabled = !!active;
  document.body.classList.toggle('generation-active', !!active);
}

function handleSendButton() {
  if (activeGeneration) stopGeneration();
  else sendPrompt();
}

async function stopGeneration() {
  const generation = activeGeneration;
  if (!generation || generation.stopping) return;
  generation.stopping = true;
  const output = generation.pending.querySelector('.final-output');
  output.dataset.i18n = 'request.stopping';
  output.textContent = tUi('request.stopping');
  updateGenerationControls();
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10000);
  try {
    // Keep the original request open until the backend has stopped its engine.
    const response = await fetch('/api/generation/stop', {
      method:'POST', headers:{'Content-Type':'application/json'},
      body:JSON.stringify({request_id:generation.id}), signal:controller.signal
    });
    const data = await response.json();
    if (!response.ok || !data.ok) throw new Error(data.error || String(response.status));
    if (activeGeneration !== generation) return;
    if (!data.cancelled) {
      // Completion already won the race; let the original response display.
      generation.stopping = false;
      output.dataset.i18n = 'request.pending';
      output.textContent = tUi('request.pending');
      updateGenerationControls();
    }
  } catch (error) {
    if (activeGeneration !== generation) return;
    generation.stopping = false;
    output.dataset.i18n = 'request.stop_failed';
    output.dataset.i18nVars = JSON.stringify({error:String(error)});
    output.textContent = tUi('request.stop_failed', {error:String(error)});
    updateGenerationControls();
  } finally {
    clearTimeout(timeout);
  }
}

async function sendPrompt() {
  if (activeGeneration) return;
  const input = document.getElementById('promptInput');
  let userText = input.value.trim();
  if (!userText && !attachedImageBase64 && !attachedTextContent) return;
  input.value = '';

  const mode = document.getElementById('taskMode').value;
  const reasoning = document.getElementById('reasoningToggle').checked;
  const uncensored = document.getElementById('uncensoredToggle').checked;
  const tier = document.getElementById('tierSelect').value;
  const webSearch = document.getElementById('webSearchToggle').checked;

  let fullPrompt = userText;
  if (attachedTextContent) {
    const header = `[Attached File: ${attachedFileName}]\n\`\`\`\n${attachedTextContent}\n\`\`\`\n\n`;
    fullPrompt = header + (userText || tUi('prompt.analyze_file'));
  } else if (!fullPrompt && attachedImageBase64) {
    fullPrompt = tUi('prompt.analyze_image');
  }

  const shownPrompt = userText || (attachedFileName ? tUi('prompt.attached', {name:attachedFileName}) : fullPrompt);
  const usedAttachmentName = attachedFileName;
  const usedImageBase64 = attachedImageBase64;
  clearAttachment();

  appendMessage('user', shownPrompt, '', '', '', '', '', '', usedAttachmentName, -1);
  const pending = appendMessage('assistant', tUi('request.pending'), '', 'ROUTING', '', '', '', '', '', -1);
  pending.querySelector('.final-output').dataset.i18n = 'request.pending';
  const requestBytes = new Uint8Array(16);
  crypto.getRandomValues(requestBytes);
  const generation = {id:Array.from(requestBytes, b => b.toString(16).padStart(2, '0')).join(''), pending, stopping:false};
  activeGeneration = generation;
  updateGenerationControls();

  try {
    let endpoint = '/api/chat';
    let payload = {
      request_id: generation.id,
      prompt: fullPrompt,
      task_mode: mode,
      thinking: reasoning,
      uncensored: uncensored,
      web_search: webSearch,
      tier: tier,
      image_base64: usedImageBase64,
      chat_id: currentChatId,
      attached_name: usedAttachmentName
    };
    if (mode === 'image') endpoint = '/api/generate-image';
    else if (mode === 'video') endpoint = '/api/generate-video';
    else if (mode === 'music') { endpoint = '/api/generate-music'; payload.tags = fullPrompt; }

    const resp = await fetch(endpoint, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload)
    });
    if (resp.status === 401) {
      pending.remove();
      await checkAuthStatus();
      return;
    }
    const data = await resp.json();
    pending.remove();
    if (data.cancelled) {
      const stopped = appendMessage('assistant', tUi('request.stopped'), '', '', '', '', '', '', '', -1);
      stopped.querySelector('.final-output').dataset.i18n = 'request.stopped';
    } else if (data.chat_id) {
      currentChatId = data.chat_id;
      await openChatSession(currentChatId, true);
    } else {
      appendMessage(
        'assistant',
        data.reply || data.error || tUi('request.empty'),
        data.thinking || '',
        data.selected_tier,
        data.routing_reason,
        data.media_url,
        data.download_url,
        data.kind,
        '',
        0
      );
    }
    await refreshStats();
  } catch (err) {
    pending.remove();
    appendMessage('assistant', tUi('request.failed', {error:String(err)}), '', 'ERROR', '', '', '', '', '', -1);
  } finally {
    if (activeGeneration === generation) {
      activeGeneration = null;
      updateGenerationControls();
      input.focus();
    }
  }
}

(async function bootstrapApp() {
  await initializeUiLanguage();
  showWelcomeBanner();
  await loadChatList();
  await refreshStats();
  setInterval(() => {
    if (!document.hidden) refreshStats();
  }, 3000);
})();
</script>
</body>
</html>
)LAIS_HTML"
        };
        std::size_t total = 0;
        for (auto sv : kChunks) total += sv.size();
        std::string out;
        out.reserve(total);
        for (auto sv : kChunks) out.append(sv.data(), sv.size());
        return out;
    }();
    return html;
}

} // namespace lais
