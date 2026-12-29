#pragma once
// ==============================================================================
// LAIS (Local AI Studio) v3.9.4 - Embedded Local Web UI
// Chunked into <12KB string_view literals for MSVC C2026 compliance.
// SPDX-License-Identifier: MIT
// ==============================================================================
#include <string>
#include <string_view>

namespace lais {

inline const std::string& get_webui_html() {
    static const std::string kHtml = []() {
        static constexpr std::string_view kChunks[] = {
            R"LAIS_HTML(<!DOCTYPE html>
<html lang="ko-KR" data-theme="dark">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>LAIS · 로컬 AI 스튜디오</title>
<style>
:root {
  --bg: #0c0f16;
  --bg-elev: #121722;
  --panel: #161c29;
  --panel-2: #1c2435;
  --border: rgba(148, 163, 184, 0.14);
  --border-strong: rgba(148, 163, 184, 0.26);
  --text: #eef2f8;
  --text-sec: #b4bfd2;
  --text-muted: #7c8aa3;
  --text-faint: rgba(148, 163, 184, 0.56);
  --accent: #3b82f6;
  --accent-hover: #2563eb;
  --accent-soft: rgba(59, 130, 246, 0.14);
  --green: #10b981;
  --amber: #f59e0b;
  --red: #ef4444;
  --code-bg: #0a0e17;
  --user-bubble: #1b2842;
  --user-border: rgba(59, 130, 246, 0.28);
  --asst-bubble: #131926;
  --shadow: 0 10px 30px rgba(0, 0, 0, 0.35);
  --radius: 12px;
}
html[data-theme="light"] {
  --bg: #f6f8fc;
  --bg-elev: #ffffff;
  --panel: #ffffff;
  --panel-2: #f1f5f9;
  --border: rgba(15, 23, 42, 0.10);
  --border-strong: rgba(15, 23, 42, 0.20);
  --text: #0f172a;
  --text-sec: #334155;
  --text-muted: #64748b;
  --text-faint: rgba(71, 85, 105, 0.58);
  --accent: #2563eb;
  --accent-hover: #1d4ed8;
  --accent-soft: rgba(37, 99, 235, 0.10);
  --green: #059669;
  --amber: #d97706;
  --red: #dc2626;
  --code-bg: #f1f5f9;
  --user-bubble: #eff6ff;
  --user-border: rgba(37, 99, 235, 0.22);
  --asst-bubble: #ffffff;
  --shadow: 0 10px 28px rgba(15, 23, 42, 0.10);
}
* { box-sizing: border-box; }
html, body {
  margin: 0; padding: 0; height: 100%;
  background: var(--bg); color: var(--text);
  font-family: -apple-system, BlinkMacSystemFont, "Pretendard", "Segoe UI", Roboto, "Noto Sans KR", sans-serif;
  font-size: 14px; line-height: 1.65;
  -webkit-font-smoothing: antialiased;
}
button, input, select, textarea { font-family: inherit; font-size: inherit; color: var(--text); }
button {
  cursor: pointer; border: 1px solid var(--border);
  background: var(--panel-2); border-radius: 8px;
  padding: 6px 11px; font-size: 12.5px; font-weight: 500;
  transition: background 0.15s, border-color 0.15s, opacity 0.15s;
}
button:hover:not(:disabled) { border-color: var(--border-strong); background: var(--accent-soft); }
button:disabled { opacity: 0.45; cursor: not-allowed; }
button.primary { background: var(--accent); border-color: var(--accent); color: #fff; }
button.primary:hover:not(:disabled) { background: var(--accent-hover); border-color: var(--accent-hover); }
button.danger { color: var(--red); border-color: rgba(239, 68, 68, 0.35); background: rgba(239, 68, 68, 0.08); }
button.danger:hover:not(:disabled) { background: rgba(239, 68, 68, 0.16); }
button.ghost { background: transparent; border-color: transparent; color: var(--text-sec); }
button.mode-btn {
  display: inline-flex; align-items: center; gap: 6px;
  padding: 5px 11px; border-radius: 999px; font-size: 12px; font-weight: 600;
  transition: background 0.15s, border-color 0.15s, color 0.15s;
}
button.mode-btn.standard {
  background: var(--surface-2); color: var(--text-muted); border-color: var(--border-strong);
}
button.mode-btn.standard:hover { color: var(--text); border-color: var(--accent); }
button.mode-btn.uncensored {
  background: rgba(245, 158, 11, 0.15); color: #f59e0b; border-color: rgba(245, 158, 11, 0.55);
}
button.mode-btn.uncensored:hover { background: rgba(245, 158, 11, 0.24); }
button.mode-btn.secret-active {
  background: rgba(168, 85, 247, 0.18); color: #c084fc; border-color: rgba(168, 85, 247, 0.6);
}
button.mode-btn.secret-active:hover { background: rgba(168, 85, 247, 0.28); }
.secret-banner {
  padding: 9px 16px;
  background: rgba(168, 85, 247, 0.12);
  border-bottom: 1px solid rgba(168, 85, 247, 0.35);
  color: var(--text); font-size: 12.5px;
  display: flex; align-items: center; justify-content: space-between; gap: 12px;
}
.secret-banner.hidden { display: none; }
button.ghost:hover:not(:disabled) { background: var(--panel-2); color: var(--text); }

input[type="text"], input[type="password"], select, textarea {
  background: var(--bg-elev); border: 1px solid var(--border);
  border-radius: 8px; padding: 7px 10px; outline: none;
  transition: border-color 0.15s;
}
input:focus, select:focus, textarea:focus { border-color: var(--accent); }
input.path-input::placeholder { font-style: italic; color: var(--text-faint); opacity: 0.85; }

/* Layout */
.app { display: flex; flex-direction: column; height: 100vh; overflow: hidden; }
header.topbar {
  display: flex; align-items: center; justify-content: space-between;
  gap: 12px; padding: 8px 16px;
  background: var(--bg-elev); border-bottom: 1px solid var(--border);
  flex-shrink: 0; z-index: 10;
}
.brand { display: flex; align-items: center; gap: 9px; font-weight: 700; font-size: 14.5px; letter-spacing: -0.01em; }
.brand-dot { width: 9px; height: 9px; border-radius: 50%; background: var(--green); box-shadow: 0 0 8px var(--green); }
.brand-ver { font-size: 11px; font-weight: 500; color: var(--text-faint); padding: 1px 6px; border: 1px solid var(--border); border-radius: 999px; }

.meters { display: flex; align-items: center; gap: 14px; font-size: 11.5px; color: var(--text-faint); }
.meter { display: flex; align-items: center; gap: 6px; }
.meter-bar { width: 64px; height: 5px; background: var(--panel-2); border-radius: 99px; overflow: hidden; }
.meter-fill { height: 100%; background: var(--accent); width: 0%; transition: width 0.3s; }
.meter-fill.warn { background: var(--amber); }
.meter-fill.crit { background: var(--red); }

.top-actions { display: flex; align-items: center; gap: 7px; }
.status-pill {
  font-size: 11.5px; color: var(--text-faint);
  padding: 3px 9px; border-radius: 99px; background: var(--panel-2);
}

.workspace { display: flex; flex: 1; min-height: 0; overflow: hidden; }

/* Sidebar */
aside.sidebar {
  width: 248px; flex-shrink: 0;
  background: var(--bg-elev); border-right: 1px solid var(--border);
  display: flex; flex-direction: column; min-height: 0;
}
.sidebar-head {
  padding: 12px; display: flex; align-items: center; justify-content: space-between;
  border-bottom: 1px solid var(--border); gap: 8px;
}
.sidebar-head span { font-size: 12px; font-weight: 600; color: var(--text-muted); text-transform: uppercase; letter-spacing: 0.03em; }
.chat-list { flex: 1; overflow-y: auto; padding: 8px; display: flex; flex-direction: column; gap: 3px; }
.chat-item {
  display: flex; align-items: center; justify-content: space-between; gap: 6px;
  padding: 8px 10px; border-radius: 8px; cursor: pointer;
  color: var(--text-sec); font-size: 13px; border: 1px solid transparent;
}
.chat-item:hover { background: var(--panel-2); color: var(--text); }
.chat-item.active { background: var(--accent-soft); color: var(--text); border-color: var(--user-border); font-weight: 500; }
.chat-item-title { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.chat-item-del { opacity: 0; padding: 2px 6px; font-size: 11px; border: none; background: transparent; color: var(--text-muted); }
.chat-item:hover .chat-item-del { opacity: 1; }
.chat-item-del:hover { color: var(--red); background: rgba(239,68,68,0.12); }
.chats-empty { padding: 18px 12px; font-size: 12.5px; color: var(--text-faint); text-align: center; }

/* Main chat column */
main.chat-col { flex: 1; display: flex; flex-direction: column; min-width: 0; min-height: 0; background: var(--bg); }
.messages {
  flex: 1; overflow-y: auto; padding: 22px 24px 16px;
  display: flex; flex-direction: column; gap: 18px;
}
.messages-inner { width: 100%; max-width: 860px; margin: 0 auto; display: flex; flex-direction: column; gap: 18px; }

.welcome-card {
  margin: 40px auto 0; max-width: 640px; padding: 26px 28px;
  background: var(--panel); border: 1px solid var(--border); border-radius: 16px;
}
.welcome-card h2 { margin: 0 0 10px; font-size: 18px; font-weight: 700; letter-spacing: -0.02em; }
.welcome-card p { margin: 6px 0; color: var(--text-sec); font-size: 13.5px; }

/* Message bubbles */
.msg { display: flex; flex-direction: column; gap: 6px; max-width: 100%; }
.msg.user { align-items: flex-end; }
.msg.assistant { align-items: flex-start; }

.msg-bubble {
  max-width: 100%; padding: 14px 18px; border-radius: 14px;
  word-wrap: break-word; overflow-wrap: anywhere;
}
.msg.user .msg-bubble {
  max-width: 82%; background: var(--user-bubble);
  border: 1px solid var(--user-border); border-bottom-right-radius: 4px;
}
.msg.assistant .msg-bubble {
  width: 100%; background: var(--asst-bubble);
  border: 1px solid var(--border); border-bottom-left-radius: 4px;
}

/* Faint engine metadata & reasoning */
.msg-meta {
  font-size: 11px; color: var(--text-faint);
  display: flex; flex-wrap: wrap; align-items: center; gap: 8px;
  margin-bottom: 6px; letter-spacing: 0.01em;
}
.msg-meta .meta-sep { opacity: 0.45; }

details.think-box {
  margin: 0 0 10px; padding: 7px 11px;
  border-radius: 8px; border: 1px solid var(--border);
  background: rgba(148, 163, 184, 0.04);
}
details.think-box summary {
  cursor: pointer; list-style: none; user-select: none;
  font-size: 11.5px; color: var(--text-faint); font-weight: 500;
  display: flex; align-items: center; gap: 6px;
}
details.think-box summary::-webkit-details-marker { display: none; }
details.think-box summary::before { content: "▸"; font-size: 10px; transition: transform 0.15s; }
details.think-box[open] summary::before { transform: rotate(90deg); }
.think-content {
  margin-top: 8px; padding-top: 8px; border-top: 1px dashed var(--border);
  font-size: 12px; line-height: 1.55; color: var(--text-faint);
  white-space: pre-wrap; max-height: 320px; overflow-y: auto;
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
}
.prompt-header {
  font-size: 12.5px; font-weight: 600; color: var(--text-muted);
  margin-bottom: 6px; display: flex; align-items: center; gap: 6px;
}
details.prompt-box {
  margin: 0; padding: 6px 10px;
  background: rgba(148, 163, 184, 0.06);
}
details.prompt-box summary {
  font-size: 11.5px; color: var(--text-faint);
  overflow: hidden;
}
.prompt-preview {
  opacity: 0.72; font-weight: 400;
  overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
  max-width: 360px; display: inline-block; vertical-align: bottom;
}
.msg.user details.prompt-box {
  border-color: var(--user-border);
  background: rgba(148, 163, 184, 0.07);
}
.msg.user details.prompt-box .think-content {
  font-family: inherit; font-size: 12.5px; color: var(--text-faint);
}

/* Readable prose & markdown */
.msg-body { font-size: 14.5px; line-height: 1.72; color: var(--text); }
.msg-body p { margin: 0 0 10px; }
.msg-body p:last-child { margin-bottom: 0; }
.msg-body h1, .msg-body h2, .msg-body h3 { margin: 14px 0 6px; font-weight: 700; line-height: 1.35; }
.msg-body h1 { font-size: 18px; }
.msg-body h2 { font-size: 16px; }
.msg-body h3 { font-size: 14.5px; }
.msg-body ul, .msg-body ol { margin: 6px 0 10px; padding-left: 22px; }
.msg-body li { margin: 3px 0; }
.msg-body code.inline-code {
  background: var(--code-bg); border: 1px solid var(--border);
  border-radius: 5px; padding: 1px 5px; font-size: 12.5px;
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
}
.code-block {
  margin: 10px 0; border-radius: 10px; overflow: hidden;
  border: 1px solid var(--border); background: var(--code-bg);
}
.code-head {
  display: flex; align-items: center; justify-content: space-between;
  padding: 5px 10px; background: rgba(148, 163, 184, 0.07);
)LAIS_HTML",
            R"LAIS_HTML(  border-bottom: 1px solid var(--border); font-size: 11px; color: var(--text-faint);
}
.code-block pre {
  margin: 0; padding: 11px 13px; overflow-x: auto;
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: 12.5px; line-height: 1.55; color: var(--text);
}
.msg-media { margin-top: 10px; display: flex; flex-direction: column; gap: 8px; }
.msg-media img, .msg-media video { max-width: 100%; max-height: 460px; border-radius: 10px; border: 1px solid var(--border); }
.msg-media audio { width: 100%; }
.runtime-prompt { margin-top: 10px; padding: 11px 13px; border-radius: 10px; border: 1px solid var(--user-border); background: var(--accent-soft); display: flex; flex-direction: column; gap: 8px; }
.runtime-prompt-title { font-size: 13px; font-weight: 600; color: var(--text); }
.msg-actions {
  display: flex; align-items: center; gap: 6px; padding: 0 4px;
  opacity: 0.72; transition: opacity 0.15s;
}
.msg:hover .msg-actions { opacity: 1; }
.msg-actions button { padding: 3px 8px; font-size: 11.5px; color: var(--text-muted); background: transparent; border-color: transparent; }
.msg-actions button:hover { background: var(--panel-2); color: var(--text); }

.attach-chip {
  display: inline-flex; align-items: center; gap: 6px;
  padding: 3px 9px; border-radius: 99px; font-size: 12px;
  background: var(--accent-soft); color: var(--text); border: 1px solid var(--user-border);
  margin-bottom: 6px;
}

/* Composer */
.composer-wrap {
  padding: 10px 20px 16px; background: var(--bg);
  border-top: 1px solid var(--border); flex-shrink: 0;
}
.composer {
  max-width: 860px; margin: 0 auto;
  background: var(--panel); border: 1px solid var(--border-strong);
  border-radius: 14px; padding: 10px 12px;
  display: flex; flex-direction: column; gap: 8px;
}
.composer-controls {
  display: flex; flex-wrap: wrap; align-items: center; gap: 8px;
  font-size: 12px; color: var(--text-sec);
}
.ctrl-group { display: inline-flex; align-items: center; gap: 5px; }
.ctrl-group select { padding: 4px 8px; font-size: 12px; border-radius: 7px; }
.toggle-pill {
  display: inline-flex; align-items: center; gap: 5px;
  padding: 4px 9px; border-radius: 99px; border: 1px solid var(--border);
  background: var(--bg-elev); cursor: pointer; font-size: 12px; user-select: none;
}
.toggle-pill input { margin: 0; accent-color: var(--accent); }
.composer-input-row { display: flex; align-items: flex-end; gap: 8px; }
#promptInput {
  flex: 1; resize: none; min-height: 44px; max-height: 180px;
  border: none; background: transparent; padding: 6px 4px;
  font-size: 14.5px; line-height: 1.55;
}
#promptInput:focus { outline: none; }
.composer-attach-row { display: flex; align-items: center; justify-content: space-between; gap: 8px; }

/* Drop overlay */
.drop-overlay {
  position: fixed; inset: 0; z-index: 100;
  background: rgba(12, 15, 22, 0.82); backdrop-filter: blur(4px);
  display: none; align-items: center; justify-content: center;
}
.drop-overlay.visible { display: flex; }
.drop-box {
  padding: 36px 48px; border-radius: 18px;
  border: 2px dashed var(--accent); background: var(--panel); text-align: center;
}

/* Modals */
.modal-backdrop {
  position: fixed; inset: 0; z-index: 60;
  background: rgba(0, 0, 0, 0.58); backdrop-filter: blur(3px);
  display: none; align-items: center; justify-content: center; padding: 18px;
}
.modal-backdrop.open { display: flex; }
#confirmModal { z-index: 60; }
.modal.compact { max-width: 420px; }
.modal-foot {
  padding: 12px 18px; border-top: 1px solid var(--border);
  display: flex; justify-content: flex-end; gap: 8px;
}
.confirm-msg {
  font-size: 13.5px; line-height: 1.6; color: var(--text-muted);
  white-space: pre-wrap; word-break: break-word; margin: 0;
}
.modal {
  width: 100%; max-width: 720px; max-height: 88vh;
  background: var(--bg-elev); border: 1px solid var(--border-strong);
  border-radius: 16px; box-shadow: var(--shadow);
  display: flex; flex-direction: column; overflow: hidden;
}
.modal.wide { max-width: 880px; }
.modal-head {
  display: flex; align-items: center; justify-content: space-between;
  padding: 14px 18px; border-bottom: 1px solid var(--border);
}
.modal-head h3 { margin: 0; font-size: 15.5px; font-weight: 700; }
.modal-tabs {
  display: flex; gap: 4px; padding: 8px 16px 0;
  border-bottom: 1px solid var(--border); background: var(--panel);
}
.tab-btn {
  border: none; border-bottom: 2px solid transparent; border-radius: 6px 6px 0 0;
  background: transparent; color: var(--text-muted); padding: 8px 13px; font-size: 13px;
}
.tab-btn.active { color: var(--text); border-bottom-color: var(--accent); background: var(--bg-elev); font-weight: 600; }
.modal-body { padding: 18px; overflow-y: auto; flex: 1; display: flex; flex-direction: column; gap: 14px; }
.tab-pane { display: none; flex-direction: column; gap: 14px; }
.tab-pane.active { display: flex; }

.field-row { display: flex; flex-direction: column; gap: 5px; }
.field-row label { font-size: 12.5px; font-weight: 600; color: var(--text-sec); }
.field-hint { font-size: 11.5px; color: var(--text-faint); }
.inline-row { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
.inline-row > input[type="text"] { flex: 1; min-width: 180px; }

.card-box {
  padding: 12px 14px; border-radius: 10px;
  background: var(--panel); border: 1px solid var(--border);
  display: flex; flex-direction: column; gap: 8px;
}
.console-out {
  background: var(--code-bg); border: 1px solid var(--border); border-radius: 8px;
  padding: 10px; font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: 12px; color: var(--text-sec); white-space: pre-wrap;
  max-height: 170px; overflow-y: auto; display: none;
}
.console-out.visible { display: block; }

.list-item {
  display: flex; align-items: center; justify-content: space-between; gap: 10px;
  padding: 9px 12px; border-radius: 9px;
  background: var(--panel); border: 1px solid var(--border);
}
.list-item-info { flex: 1; min-width: 0; }
.list-item-title { font-weight: 600; font-size: 13px; word-break: break-all; }
.list-item-sub { font-size: 11.5px; color: var(--text-faint); }

.badge {
  display: inline-block; padding: 1px 7px; border-radius: 99px; font-size: 11px; font-weight: 600;
  background: var(--panel-2); color: var(--text-sec); border: 1px solid var(--border);
}
.badge.ok { color: var(--green); border-color: rgba(16,185,129,0.35); background: rgba(16,185,129,0.1); }
.badge.warn { color: var(--amber); border-color: rgba(245,158,11,0.35); background: rgba(245,158,11,0.1); }

.progress-bar { width: 100%; height: 6px; background: var(--panel-2); border-radius: 99px; overflow: hidden; }
.progress-fill { height: 100%; background: var(--accent); width: 0%; transition: width 0.25s; }
.toast {
  position: fixed; bottom: 20px; right: 20px; z-index: 120;
  padding: 10px 15px; border-radius: 10px; font-size: 13px;
  background: var(--panel-2); border: 1px solid var(--border-strong);
  box-shadow: var(--shadow); opacity: 0; pointer-events: none; transition: opacity 0.2s;
}
.toast.show { opacity: 1; }
.hidden { display: none !important; }

@media (max-width: 780px) {
  aside.sidebar { display: none; }
  .meters { display: none; }
}

/* Collapsible Generation Queue Bar */
.queue-bar {
  margin: 8px 16px 0; border-radius: 10px; border: 1px solid var(--border-strong);
  background: var(--panel); box-shadow: 0 2px 10px rgba(0,0,0,0.12); overflow: hidden;
  flex-shrink: 0;
}
.queue-head {
  display: flex; align-items: center; justify-content: space-between; gap: 8px;
  padding: 7px 12px; background: var(--panel-2); cursor: pointer; user-select: none;
  font-size: 12.5px; font-weight: 600;
}
.queue-head-left { display: flex; align-items: center; gap: 8px; min-width: 0; }
.queue-head-right { display: flex; align-items: center; gap: 6px; flex-shrink: 0; }
.queue-head button { padding: 3px 8px; font-size: 11.5px; }
.queue-list {
  display: flex; flex-direction: column; gap: 5px;
  padding: 8px 10px; max-height: 180px; overflow-y: auto;
  border-top: 1px solid var(--border);
}
.queue-item {
  display: flex; align-items: center; justify-content: space-between; gap: 8px;
  padding: 6px 9px; border-radius: 8px; background: var(--panel-2);
  border: 1px solid var(--border); font-size: 12px;
}
.queue-item-info { display: flex; align-items: center; gap: 7px; flex: 1; min-width: 0; }
.queue-item-text { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; color: var(--text); }
.queue-item-chat { font-size: 11px; color: var(--text-faint); white-space: nowrap; max-width: 120px; overflow: hidden; text-overflow: ellipsis; }
.queue-pill {
  font-size: 10.5px; font-weight: 700; padding: 1px 7px; border-radius: 99px; flex-shrink: 0;
}
.queue-pill.running { background: rgba(59,130,246,0.16); color: var(--accent); border: 1px solid rgba(59,130,246,0.35); }
.queue-pill.queued  { background: rgba(245,158,11,0.14); color: var(--amber); border: 1px solid rgba(245,158,11,0.32); }
.queue-pill.paused  { background: rgba(148,163,184,0.16); color: var(--text-sec); border: 1px solid var(--border-strong); }

/* Chat list three-dot button & floating menu */
.chat-item-more {
  opacity: 0.65; background: transparent; border: none; color: var(--text-sec);
  padding: 2px 6px; border-radius: 6px; font-size: 15px; line-height: 1; cursor: pointer;
  flex-shrink: 0;
}
.chat-item:hover .chat-item-more, .chat-item.active .chat-item-more { opacity: 1; }
.chat-item-more:hover { background: var(--panel-2); color: var(--text); }
.chat-popover {
  position: fixed; z-index: 130; min-width: 148px; padding: 5px;
  border-radius: 10px; background: var(--panel); border: 1px solid var(--border-strong);
  box-shadow: var(--shadow); display: flex; flex-direction: column; gap: 2px;
}
.chat-popover button {
  width: 100%; text-align: left; background: transparent; border: none;
  padding: 7px 10px; border-radius: 7px; font-size: 12.5px; color: var(--text);
  display: flex; align-items: center; gap: 6px;
}
.chat-popover button:hover { background: var(--panel-2); }
.chat-popover button.danger-item { color: var(--red, #ef4444); }

/* Hugging Face inline expandable card */
.hf-card {
  display: flex; flex-direction: column; border-radius: 9px;
  background: var(--panel); border: 1px solid var(--border); overflow: hidden;
}
.hf-card-head {
  display: flex; align-items: center; justify-content: space-between; gap: 10px;
  padding: 9px 12px;
}
.hf-inline-files {
  display: flex; flex-direction: column; gap: 6px;
  padding: 8px 12px 10px; background: var(--panel-2);
  border-top: 1px solid var(--border);
}

/* Model Role Assignment rows */
.assign-row {
  display: flex; align-items: center; justify-content: space-between; gap: 10px; flex-wrap: wrap;
  padding: 9px 12px; border-radius: 9px; background: var(--panel); border: 1px solid var(--border);
}
.assign-row-label { display: flex; flex-direction: column; gap: 2px; min-width: 185px; flex: 1; }
.assign-row-label strong { font-size: 13px; }
.assign-row-label span { font-size: 11px; color: var(--text-faint); }
.assign-row select { flex: 1.4; min-width: 220px; max-width: 380px; }


.profile-card {
  display: flex; flex-direction: column; gap: 6px; padding: 10px 12px;
  border-radius: 9px; background: var(--panel); border: 1px solid var(--border);
}
.profile-card-head { display: flex; align-items: flex-start; justify-content: space-between; gap: 10px; flex-wrap: wrap; }
)LAIS_HTML",
            R"LAIS_HTML(.profile-keys { font-size: 11px; color: var(--text-faint); line-height: 1.45; word-break: break-all; }
.profile-pick-list {
  display: flex; flex-direction: column; gap: 5px; max-height: 220px; overflow-y: auto;
  padding: 6px; border-radius: 8px; background: var(--panel); border: 1px solid var(--border);
}
.profile-pick-row {
  display: flex; align-items: center; gap: 8px; padding: 5px 8px; border-radius: 6px;
  font-size: 12.5px; cursor: pointer;
}
.profile-pick-row:hover { background: var(--panel-2); }

</style>
</head>
<body>
<div class="app">
  <header class="topbar">
    <div class="brand">
      <span class="brand-dot" id="statusDot"></span>
      <span>LAIS</span>
      <span class="brand-ver">v3.9.4</span>
      <span class="status-pill" id="statusText" data-i18n="status.idle">대기 중</span>
    </div>
    <div class="meters">
      <div class="meter">
        <span data-i18n="status.vram">GPU</span>
        <div class="meter-bar"><div class="meter-fill" id="vramBar"></div></div>
        <span id="vramLabel">-</span>
      </div>
      <div class="meter">
        <span data-i18n="status.dram">RAM</span>
        <div class="meter-bar"><div class="meter-fill" id="dramBar"></div></div>
        <span id="dramLabel">-</span>
      </div>
    </div>
    <div class="top-actions">
      <button id="releaseMemBtn" data-i18n="memory.release">메모리 해제</button>
      <button id="modelsOpenBtn" data-i18n="models.open" data-i18n-title="models.tooltip">📦 모델</button>
      <button id="settingsOpenBtn" data-i18n="settings.open" data-i18n-title="settings.tooltip">⚙️ 설정</button>
    </div>
  </header>

  <div class="workspace">
    <aside class="sidebar">
      <div class="sidebar-head">
        <span data-i18n="chats.title">대화 목록</span>
        <button id="newChatBtn" class="primary" data-i18n="chats.new">+ 새 대화</button>
      </div>
      <div class="chat-list" id="chatList"></div>
    </aside>

    <main class="chat-col">
      <div class="secret-banner hidden" id="secretBanner">
        <span data-i18n="secret.banner">🕵️ 시크릿 모드 활성화됨 — 대화 내용·메모리·생성된 결과물이 저장되지 않습니다. 필요한 파일은 종료 전에 다운로드해 주세요.</span>
        <button type="button" class="danger" id="secretBannerExitBtn" data-i18n="secret.exit_btn">시크릿 모드 종료</button>
      </div>
      <div class="queue-bar hidden" id="queueBar">
        <div class="queue-head" id="queueHead">
          <div class="queue-head-left">
            <span id="queueChevron">▾</span>
            <span data-i18n="queue.title">생성 대기열</span>
            <span class="badge" id="queueCountBadge">0</span>
            <span class="badge warn hidden" id="queueParallelBadge" data-i18n="queue.parallel_badge">🧪 동시실행</span>
          </div>
          <div class="queue-head-right">
            <button type="button" id="queuePauseBtn" data-i18n="queue.pause">⏸ 일시정지</button>
            <button type="button" class="danger" id="queueClearBtn" data-i18n="queue.clear">전체 취소</button>
          </div>
        </div>
        <div class="queue-list" id="queueList"></div>
      </div>
      <div class="messages" id="messagesScroll">
        <div class="messages-inner" id="messagesInner"></div>
      </div>

      <div class="composer-wrap">
        <div class="composer">
          <div class="composer-controls">
            <div class="ctrl-group">
              <span data-i18n="task.label">작업</span>
              <select id="taskSelect">
                <option value="chat" data-i18n="task.chat">대화·추론</option>
                <option value="coder" data-i18n="task.coder">작업 (Tasks)</option>
                <option value="image" data-i18n="task.image">이미지 생성</option>
                <option value="video" data-i18n="task.video">영상 생성</option>
                <option value="music" data-i18n="task.music">음악·보컬</option>
              </select>
            </div>
            <div class="ctrl-group">
              <span data-i18n="tier.label">품질</span>
              <select id="tierSelect">
                <option value="auto" data-i18n="tier.auto">자동 (VRAM 맞춤)</option>
                <option value="high" data-i18n="tier.high">고품질</option>
                <option value="eco" data-i18n="tier.eco">경량 (VRAM 절약)</option>
              </select>
            </div>
            <div class="ctrl-group hidden" id="videoDurationWrap">
              <span data-i18n="video.duration">영상 길이</span>
              <select id="videoDurationSelect">
                <option value="5">5s</option>
                <option value="15">15s</option>
                <option value="30" selected>30s</option>
                <option value="60">60s</option>
                <option value="90">90s</option>
                <option value="120">120s</option>
              </select>
            </div>
            <label class="toggle-pill" data-i18n-title="reasoning.tooltip">
              <input type="checkbox" id="reasoningToggle" checked>
              <span data-i18n="reasoning.label">추론</span>
            </label>
            <label class="toggle-pill" data-i18n-title="python.tooltip">
              <input type="checkbox" id="pythonExecToggle" checked>
              <span data-i18n="python.label">워크스페이스 실행</span>
            </label>
            <label class="toggle-pill">
              <input type="checkbox" id="searchToggle">
              <span data-i18n="search.label">웹 검색</span>
            </label>
          </div>

          <div id="attachmentPreview" class="hidden"></div>

          <div class="composer-input-row">
            <textarea id="promptInput" rows="1" data-i18n-placeholder="prompt.placeholder"></textarea>
            <button id="stopBtn" class="danger hidden" data-i18n="prompt.stop" data-i18n-title="prompt.stop_tooltip">■ 중지</button>
            <button id="sendBtn" class="primary" data-i18n="prompt.send">보내기</button>
          </div>

          <div class="composer-attach-row">
            <div>
              <input type="file" id="fileInput" class="hidden">
              <button id="chooseFileBtn" class="ghost" data-i18n="attachment.choose">📎 파일 / ZIP 첨부</button>
            </div>
            <div class="inline-row">
              <button id="secretModeBtn" type="button" class="mode-btn standard" data-i18n="secret.btn" data-i18n-title="secret.tooltip" aria-pressed="false">🕵️ 시크릿 모드</button>
              <button id="modeToggleBtn" type="button" class="mode-btn standard" data-i18n-title="mode.tooltip" aria-pressed="false">🛡️ 검열 모드 (일반)</button>
            </div>
          </div>
        </div>
      </div>
    </main>
  </div>
</div>

<div class="drop-overlay" id="dropOverlay">
  <div class="drop-box">
    <h3 data-i18n="drop.title">파일 또는 프로젝트 압축파일을 여기에 놓으세요</h3>
    <p class="field-hint" data-i18n="drop.help">ZIP/TAR 프로젝트는 LAIS 가상환경에 자동 압축 해제됩니다.</p>
  </div>
</div>

<!-- Settings Modal -->
<div class="modal-backdrop" id="settingsModal">
  <div class="modal">
    <div class="modal-head">
      <h3 data-i18n="settings.title">⚙️ 설정</h3>
      <button class="ghost" id="settingsCloseBtn">✕</button>
    </div>
    <div class="modal-tabs" id="settingsTabs">
      <button class="tab-btn active" data-tab="general" data-i18n="settings.tab_general">일반</button>
      <button class="tab-btn" data-tab="paths" data-i18n="settings.tab_paths">저장 경로</button>
      <button class="tab-btn" data-tab="python" data-i18n="settings.tab_python">Python · 가상환경</button>
      <button class="tab-btn" data-tab="cache" data-i18n="settings.tab_cache">캐시 · 정리</button>
      <button class="tab-btn" data-tab="memory" data-i18n="settings.tab_memory">🧠 메모리</button>
    </div>
    <div class="modal-body">
      <!-- General Tab -->
      <div class="tab-pane active" id="tab-general">
        <div class="field-row">
          <label data-i18n="language.label">인터페이스 언어</label>
          <select id="languageSelect" class="ui-language-select">
            <option value="ko-kr">한국어 (Korean)</option>
            <option value="en-us">English (US)</option>
          </select>
        </div>
        <div class="field-row">
          <label data-i18n="settings.theme">화면 테마</label>
          <div class="inline-row">
            <button id="themeDarkBtn" data-i18n="theme.dark_mode">🌙 다크 모드</button>
            <button id="themeLightBtn" data-i18n="theme.light_mode">☀️ 라이트 모드</button>
          </div>
        </div>
        <div class="field-row">
          <label data-i18n="settings.models">모델 모드</label>
          <div class="inline-row">
            <button type="button" id="modeStandardBtn" data-i18n="mode.standard">🛡️ 검열 모드 (일반)</button>
            <button type="button" id="modeUncensoredBtn" data-i18n="mode.uncensored">🔓 무검열 모드</button>
          </div>
        </div>
        <div class="card-box">
          <label class="toggle-pill" style="border:none;background:transparent;padding:0">
            <input type="checkbox" id="vramOffloadToggle" checked>
            <span style="font-weight:600" data-i18n="settings.vram_offload">VRAM 부족 시 임시파일 청크 오프로드</span>
          </label>
          <div class="field-hint" data-i18n="settings.vram_offload_desc">VRAM이 부족할 때 레이어·KV 캐시·영상 청크를 LAIS 임시 폴더로 분산 처리합니다.</div>
        </div>
        <div class="card-box">
          <label class="toggle-pill" style="border:none;background:transparent;padding:0">
            <input type="checkbox" id="experimentalParallelToggle">
            <span style="font-weight:600" data-i18n="settings.experimental_parallel">🧪 [실험적] 대기열 동시 실행 잠금 해제 (최대 2개)</span>
          </label>
          <div class="field-hint" data-i18n="settings.experimental_parallel_desc">기본값(1회 1작업 순차 실행)을 해제해 최대 2개 요청을 동시에 실행합니다. VRAM/DRAM 사용량이 크게 증가할 수 있습니다.</div>
        </div>
        <div class="field-row">
          <label data-i18n="settings.hf_token">Hugging Face 액세스 토큰 (선택)</label>
          <input type="password" id="hfTokenInput" data-i18n-placeholder="settings.hf_token_placeholder">
        </div>
        <div class="inline-row">
          <button class="primary" id="saveGeneralBtn" data-i18n="settings.save_general">설정 저장</button>
        </div>
      </div>

      <!-- Paths Tab -->
      <div class="tab-pane" id="tab-paths">
        <div class="field-hint" data-i18n="settings.paths_desc">비워 두면 기본 LAIS 폴더 내부 경로를 사용합니다.</div>
        <div class="field-row">
          <label data-i18n="settings.path_models">모델 저장 폴더</label>
          <input type="text" id="pathModelsInput" class="path-input">
        </div>
        <div class="field-row">
          <label data-i18n="settings.path_chats">대화 내용 저장 폴더</label>
          <input type="text" id="pathChatsInput" class="path-input">
        </div>
        <div class="field-row">
)LAIS_HTML",
            R"LAIS_HTML(          <label data-i18n="settings.path_outputs">생성 결과물 폴더</label>
          <input type="text" id="pathOutputsInput" class="path-input">
        </div>
        <div class="field-row">
          <label data-i18n="settings.path_cache">캐시 데이터 폴더</label>
          <input type="text" id="pathCacheInput" class="path-input">
        </div>
        <div class="field-row">
          <label data-i18n="settings.path_venvs">Python 가상환경 폴더</label>
          <input type="text" id="pathVenvsInput" class="path-input">
        </div>
        <div class="field-row">
          <label data-i18n="settings.path_workspaces">채팅 작업공간 폴더</label>
          <input type="text" id="pathWorkspacesInput" class="path-input">
        </div>
        <div class="field-row">
          <label data-i18n="settings.path_memory">메모리·파인튜닝 폴더</label>
          <input type="text" id="pathMemoryInput" class="path-input">
        </div>
        <div class="inline-row">
          <button class="primary" id="savePathsBtn" data-i18n="settings.save_paths">경로 설정 저장</button>
        </div>
      </div>

      <!-- Python & Venvs Tab -->
      <div class="tab-pane" id="tab-python">
        <div class="card-box">
          <div style="display:flex;justify-content:space-between;align-items:center">
            <strong data-i18n="settings.python_status">현재 Python 런타임</strong>
            <span class="badge" id="pyStatusBadge">-</span>
          </div>
          <div class="field-hint" id="pyStatusPath">-</div>
          <div class="inline-row">
            <button class="primary" id="pyInstallPortableBtn" data-i18n="settings.python_install_portable">⬇ 포터블 Python 설치</button>
            <button id="pyOpenConsoleBtn" data-i18n="settings.python_open_console">💻 Python / pip 콘솔 열기</button>
          </div>
        </div>

        <div class="field-row">
          <label data-i18n="settings.python_path">Python 실행 파일 경로 (사용자 지정)</label>
          <div class="inline-row">
            <input type="text" id="pythonPathInput" class="path-input" data-i18n-placeholder="settings.python_path_placeholder">
            <button class="primary" id="savePythonPathBtn" data-i18n="settings.save_general">저장</button>
          </div>
        </div>

        <div class="card-box">
          <div style="display:flex;justify-content:space-between;align-items:center">
            <strong data-i18n="settings.ffmpeg_status">현재 FFmpeg 런타임</strong>
            <span class="badge" id="ffStatusBadge">-</span>
          </div>
          <div class="field-hint" id="ffStatusPath">-</div>
          <div class="inline-row">
            <button class="primary" id="ffInstallPortableBtn" data-i18n="settings.ffmpeg_install_portable">⬇ 포터블 FFmpeg 설치 (LAIS 폴더)</button>
          </div>
        </div>

        <div class="field-row">
          <label data-i18n="settings.ffmpeg_path">FFmpeg 실행 파일 경로 (사용자 지정)</label>
          <div class="inline-row">
            <input type="text" id="ffmpegPathInput" class="path-input" data-i18n-placeholder="settings.ffmpeg_path_placeholder">
            <button class="primary" id="saveFfmpegPathBtn" data-i18n="settings.save_general">저장</button>
          </div>
        </div>

        <div class="card-box">
          <label style="font-size:12.5px;font-weight:600" data-i18n="settings.python_pip_label">pip 명령 실행 (가상환경)</label>
          <div class="inline-row">
            <input type="text" id="pipCmdInput" data-i18n-placeholder="settings.python_pip_placeholder">
            <button id="pipRunBtn" data-i18n="settings.python_pip_run">실행</button>
          </div>
          <pre class="console-out" id="pipConsoleOut"></pre>
        </div>

        <div class="card-box">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap">
            <strong data-i18n="settings.python_venvs_title">채팅별 Python 가상환경 관리</strong>
            <div class="inline-row">
              <button id="cleanUnusedVenvsBtn" data-i18n="settings.python_clean_unused_venvs">🧹 미사용 정리</button>
              <button class="danger" id="cleanAllVenvsBtn" data-i18n="settings.python_clean_all_venvs">🧹 전체 정리</button>
            </div>
          </div>
          <div id="venvList" style="display:flex;flex-direction:column;gap:6px"></div>
        </div>
      </div>

      <!-- Cache Tab -->
      <div class="tab-pane" id="tab-cache">
        <div class="card-box">
          <strong data-i18n="settings.cache_title">캐시 및 임시 파일 정리</strong>
          <div class="field-hint" data-i18n="settings.cache_desc">임시 다운로드, pip 캐시, Hugging Face 캐시, VRAM 청크 임시파일, 로그를 삭제합니다.</div>
          <div id="cacheBreakdown" style="display:flex;flex-direction:column;gap:6px"></div>
          <div class="inline-row">
            <button class="danger" id="clearCacheBtn" data-i18n="settings.cache_clear">🗑 캐시 데이터 삭제</button>
            <button id="refreshCacheBtn" data-i18n="models.refresh">↻ 새로고침</button>
          </div>
        </div>
      </div>

      <!-- Memory & Fine-Tuning Tab -->
      <div class="tab-pane" id="tab-memory">
        <div class="card-box">
          <strong data-i18n="settings.memory_title">사용자 메모리 & 파인튜닝 데이터셋 (LAIS/memory)</strong>
          <div class="field-hint" data-i18n="settings.memory_desc">원본 모델 가중치는 절대 수정하지 않고, 사용자 선호/기억(profile_memory.json)과 LoRA 파인튜닝용 대화 데이터셋(finetune_dataset.jsonl)을 LAIS/memory 폴더에 별도 저장합니다.</div>
          <div class="field-hint" id="memoryStatsText">-</div>
          <div class="field-hint" id="memoryDirText" style="font-style:italic">-</div>
          <div class="inline-row">
            <input type="text" id="memoryAddInput" style="flex:1" data-i18n-placeholder="settings.memory_add_placeholder">
            <button type="button" class="primary" id="memoryAddBtn" data-i18n="settings.memory_add_btn">+ 기억 추가</button>
          </div>
          <div class="inline-row">
            <input type="text" id="memoryWebTopicInput" style="flex:1" data-i18n-placeholder="settings.memory_web_placeholder">
            <button type="button" id="memoryWebRefreshBtn" data-i18n="settings.memory_web_btn">🌐 웹 가중치 최신화</button>
          </div>
          <div class="inline-row">
            <button type="button" id="memoryOpenFolderBtn" data-i18n="settings.memory_open_folder">📂 메모리 폴더 열기</button>
            <button type="button" class="danger" id="memoryClearProfileBtn" data-i18n="settings.memory_clear_profile">기억 목록 비우기</button>
            <button type="button" class="danger" id="memoryClearDatasetBtn" data-i18n="settings.memory_clear_dataset">파인튜닝 데이터 초기화</button>
          </div>
          <div id="memoryList" style="display:flex;flex-direction:column;gap:6px;max-height:220px;overflow-y:auto"></div>
        </div>
      </div>
    </div>
  </div>
</div>

<!-- Model Manager Modal -->
<div class="modal-backdrop" id="modelsModal">
  <div class="modal wide">
    <div class="modal-head">
      <h3 data-i18n="models.title">📦 모델 관리</h3>
      <div class="inline-row">
        <button id="modelsOpenFolderBtn" data-i18n="models.open_folder">📂 폴더 열기</button>
        <button id="modelsRefreshBtn" data-i18n="models.refresh">↻ 새로고침</button>
        <button class="ghost" id="modelsCloseBtn">✕</button>
      </div>
    </div>
    <div class="modal-tabs" id="modelsTabs">
      <button class="tab-btn active" data-tab="catalog" data-i18n="models.tab_catalog">기본 카탈로그</button>
      <button class="tab-btn" data-tab="assign" data-i18n="models.tab_assign">🎯 기능별 모델 할당</button>
      <button class="tab-btn" data-tab="hf" data-i18n="models.tab_hf">🤗 Hugging Face 직접 다운로드</button>
    </div>
    <div class="modal-body">
      <div id="dlProgressBox" class="card-box hidden">
        <div style="display:flex;justify-content:space-between;align-items:center;gap:8px">
          <span id="dlProgressText" style="font-size:12.5px;font-weight:600">-</span>
          <button class="danger" id="dlCancelBtn" data-i18n="models.cancel">■ 취소</button>
        </div>
        <div class="progress-bar"><div class="progress-fill" id="dlProgressFill"></div></div>
      </div>

      <!-- Catalog Tab -->
      <div class="tab-pane active" id="mtab-catalog">
        <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap">
          <span class="field-hint" id="modelsSummary">-</span>
          <div class="inline-row">
            <button type="button" id="modelsProfilesBtn" data-i18n="models.profiles_btn">📋 프로필</button>
            <button type="button" id="modelsInstallAllBtn" data-i18n="models.install_all">⬇ 전체 설치</button>
          </div>
        </div>
        <div id="catalogList" style="display:flex;flex-direction:column;gap:8px"></div>
      </div>

      <!-- Role Assignment Tab -->
      <div class="tab-pane" id="mtab-assign">
        <div class="field-hint" data-i18n="models.assign_desc">각 기능에 사용할 모델을 지정합니다. Hugging Face에서 다운로드한 모델도 바로 할당할 수 있으며, 기본값은 카탈로그 모델이 자동 할당됩니다.</div>
        <div id="assignList" style="display:flex;flex-direction:column;gap:8px"></div>
        <div class="inline-row" style="justify-content:flex-end;margin-top:6px">
          <button type="button" id="resetAssignBtn" data-i18n="models.assign_reset">↺ 기본값 복원</button>
          <button type="button" class="primary" id="saveAssignBtn" data-i18n="models.assign_save">💾 할당 저장</button>
        </div>
      </div>

      <!-- Hugging Face Direct Tab -->
      <div class="tab-pane" id="mtab-hf">
        <div class="inline-row">
          <input type="text" id="hfSearchInput" data-i18n-placeholder="models.hf_search_placeholder">
          <select id="hfSubdirSelect" style="width:120px">
            <option value="llm">llm</option>
            <option value="image">image</option>
            <option value="video">video</option>
            <option value="music">music</option>
            <option value="hf">hf</option>
          </select>
          <button class="primary" id="hfSearchBtn" data-i18n="models.hf_search_btn">검색</button>
        </div>
        <div id="hfResultsList" style="display:flex;flex-direction:column;gap:8px"></div>
      </div>
    </div>
  </div>
</div>

<!-- Download Profiles Modal -->
<div class="modal-backdrop" id="profilesModal" role="dialog" aria-modal="true">
  <div class="modal wide">
    <div class="modal-head">
      <h3 data-i18n="profiles.title">📋 다운로드 프로필</h3>
      <button class="ghost" id="profilesCloseBtn" aria-label="Close">✕</button>
    </div>
    <div class="modal-tabs" id="profilesTabs">
      <button class="tab-btn active" data-tab="list" data-i18n="profiles.tab_list">프로필 목록</button>
      <button class="tab-btn" data-tab="create" data-i18n="profiles.tab_create">➕ 새 프로필 만들기</button>
)LAIS_HTML",
            R"LAIS_HTML(      <button class="tab-btn" data-tab="import" data-i18n="profiles.tab_import">📥 공유 프로필 가져오기</button>
    </div>
    <div class="modal-body">
      <div class="tab-pane active" id="ptab-list">
        <div class="field-hint" data-i18n="profiles.desc">스탠다드·에코·무검열 등 목적에 맞는 필수 모델 묶음을 한 번에 다운로드하거나, 나만의 프로필을 만들어 JSON으로 공유할 수 있습니다.</div>
        <div id="profilesList" style="display:flex;flex-direction:column;gap:8px"></div>
      </div>

      <div class="tab-pane" id="ptab-create">
        <div class="field-row">
          <label data-i18n="profiles.name_label">프로필 이름</label>
          <input type="text" id="profNameInput" maxlength="80" data-i18n-placeholder="profiles.name_placeholder">
        </div>
        <div class="field-row">
          <label data-i18n="profiles.desc_label">설명 (선택)</label>
          <input type="text" id="profDescInput" maxlength="160" data-i18n-placeholder="profiles.desc_placeholder">
        </div>
        <div class="field-row">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:6px;flex-wrap:wrap">
            <label data-i18n="profiles.models_label">포함할 모델 선택</label>
            <span class="field-hint" id="profPickSummary">0 · 0.0 GB</span>
          </div>
          <div class="inline-row" style="flex-wrap:wrap;gap:5px">
            <button type="button" class="ghost" data-pfilter="all" data-i18n="profiles.filter_all">전체</button>
            <button type="button" class="ghost" data-pfilter="std" data-i18n="profiles.filter_std">스탠다드</button>
            <button type="button" class="ghost" data-pfilter="unc" data-i18n="profiles.filter_unc">무검열</button>
            <button type="button" class="ghost" data-pfilter="eco" data-i18n="profiles.filter_eco">에코</button>
            <button type="button" class="ghost" data-pfilter="high" data-i18n="profiles.filter_high">고품질</button>
            <button type="button" class="ghost" data-pfilter="clear" data-i18n="profiles.filter_clear">해제</button>
          </div>
          <div class="profile-pick-list" id="profPickList"></div>
        </div>
        <div class="inline-row" style="justify-content:flex-end">
          <button type="button" class="primary" id="profSaveBtn" data-i18n="profiles.save">💾 프로필 저장</button>
        </div>
      </div>

      <div class="tab-pane" id="ptab-import">
        <div class="field-hint" data-i18n="profiles.import_desc">다른 사용자가 공유한 프로필 JSON을 붙여넣거나 .json 파일을 선택해 가져올 수 있습니다.</div>
        <div class="inline-row">
          <input type="file" id="profImportFile" accept=".json,application/json" class="hidden">
          <button type="button" id="profImportFileBtn" data-i18n="profiles.import_file">📂 JSON 파일 불러오기</button>
        </div>
        <textarea id="profImportText" rows="7" style="width:100%;font-family:monospace;font-size:12px" data-i18n-placeholder="profiles.import_placeholder"></textarea>
        <div class="inline-row" style="justify-content:flex-end">
          <button type="button" class="primary" id="profImportBtn" data-i18n="profiles.import_btn">📥 프로필 가져오기</button>
        </div>
      </div>
    </div>
  </div>
</div>

<!-- Reusable Confirmation Modal -->
<div class="modal-backdrop" id="confirmModal" role="dialog" aria-modal="true" aria-labelledby="confirmTitle">
  <div class="modal compact">
    <div class="modal-head">
      <h3 id="confirmTitle" data-i18n="confirm.title">확인</h3>
      <button class="ghost" id="confirmCloseBtn" aria-label="Close">✕</button>
    </div>
    <div class="modal-body">
      <p class="confirm-msg" id="confirmMessage"></p>
    </div>
    <div class="modal-foot">
      <button id="confirmCancelBtn" data-i18n="confirm.cancel">취소</button>
      <button class="danger" id="confirmOkBtn" data-i18n="confirm.delete">삭제</button>
    </div>
  </div>
</div>

<!-- Rename Chat Modal -->
<div class="modal-backdrop" id="renameModal" role="dialog" aria-modal="true" aria-labelledby="renameTitle">
  <div class="modal compact">
    <div class="modal-head">
      <h3 id="renameTitle" data-i18n="chats.rename_title">대화 제목 수정</h3>
      <button class="ghost" id="renameCloseBtn" aria-label="Close">✕</button>
    </div>
    <div class="modal-body">
      <input type="text" id="renameInput" maxlength="120" data-i18n-placeholder="chats.rename_placeholder">
    </div>
    <div class="modal-foot">
      <button id="renameCancelBtn" data-i18n="confirm.cancel">취소</button>
      <button class="primary" id="renameSaveBtn" data-i18n="chats.rename_save">저장</button>
    </div>
  </div>
</div>

<!-- Floating Chat Context Menu -->
<div class="chat-popover hidden" id="chatContextMenu" role="menu"></div>

<div class="toast" id="toast"></div>

<script>
// Native IPC bridge (Windows WebView2 & Linux WebKitGTK) — zero HTTP server.
(function() {
  const hasWin = !!(window.chrome && window.chrome.webview && window.chrome.webview.postMessage);
  const hasGtk = !!(window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.lais);
  if (!hasWin && !hasGtk) return;
  const pending = new Map();
  let nextId = 1;
  window.__laisOnBridgeResponse = function(msg) {
    if (typeof msg === 'string') { try { msg = JSON.parse(msg); } catch { return; } }
    if (!msg || !pending.has(msg.id)) return;
    const entry = pending.get(msg.id);
    pending.delete(msg.id);
    const status = msg.status || 200;
    const bodyText = typeof msg.body === 'string' ? msg.body : JSON.stringify(msg.body ?? {});
    entry.resolve({
      ok: status >= 200 && status < 300,
      status,
      headers: { get: k => k && k.toLowerCase() === 'content-type' ? (msg.content_type || 'application/json') : null },
      text: async () => bodyText,
      json: async () => JSON.parse(bodyText || '{}')
    });
  };
  if (hasWin) window.chrome.webview.addEventListener('message', ev => window.__laisOnBridgeResponse(ev.data));
  const origFetch = window.fetch ? window.fetch.bind(window) : null;
  window.fetch = function(input, init) {
    const url = typeof input === 'string' ? input : (input && input.url ? input.url : '');
    let path = url;
    try { const u = new URL(url, window.location.href); path = u.pathname + u.search; } catch {}
    if (path.startsWith('/api/') || path.startsWith('/v1/') || path === '/health') {
      const id = String(nextId++);
      const method = (init && init.method ? init.method : 'GET').toUpperCase();
      const body = (init && typeof init.body === 'string') ? init.body : '';
      const payload = JSON.stringify({ id, method, path, body });
      return new Promise(resolve => {
        pending.set(id, { resolve });
        if (hasWin) window.chrome.webview.postMessage(payload);
        else window.webkit.messageHandlers.lais.postMessage(payload);
      });
    }
    return origFetch ? origFetch(input, init) : Promise.reject(new Error('Unsupported fetch'));
  };
})();

const FALLBACK_EN = {
  "app.title":"LAIS · Local AI Studio","status.idle":"Idle","status.routing":"Working","status.error":"Error",
  "welcome.title":"LAIS · Local AI Workspace","welcome.models":"Supports standard/uncensored pipelines and direct Hugging Face downloads.",
  "welcome.language":"Language, theme, custom paths, Python venvs, and cache live in ⚙️ Settings.",
  "welcome.tools":"Drop a ZIP/TAR project archive to auto-extract and run Python inside an isolated LAIS venv.",
  "chats.empty":"No saved conversations yet.","thinking.show":"Reasoning & execution trace",
  "copy.prompt":"Copy","copy.result":"Copy","copy.done":"✓ Copied","branch.here":"Branch","branch.edit":"Edit & branch",
  "request.pending":"Generating response…","request.stopped":"Generation stopped.","settings.saved":"Settings saved.",
  "models.hf_empty":"No results found.","models.hf_downloading":"Download started"
};
let uiStrings = {...FALLBACK_EN};
let currentLang = localStorage.getItem('lais_lang') || 'ko-kr';
let currentChatId = '';
let currentMessages = [];
let attachedFile = null; // { name, isImage, isBinary, data }
let isBusy = false;
let currentRequestId = '';
let lastRequestSnapshot = null;
let currentSettings = {};
let dlPollTimer = null;

function tUi(key, vars = {}) {
  const tpl = uiStrings[key] || FALLBACK_EN[key] || key;
  return tpl.replace(/\{([a-zA-Z0-9_]+)\}/g, (m, k) => (k in vars ? String(vars[k]) : m));
}
function showToast(msg) {
  const el = document.getElementById('toast');
  el.textContent = msg;
  el.classList.add('show');
  clearTimeout(el._t);
  el._t = setTimeout(() => el.classList.remove('show'), 2600);
}
function escHtml(s) {
  return String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}
function fmtMb(mb) {
  const n = Number(mb || 0);
  if (n >= 1024) return (n / 1024).toFixed(2) + ' GB';
  return n.toFixed(1) + ' MB';
}
function fmtBytes(b) {
  const n = Number(b || 0);
  if (n >= 1e9) return (n / 1e9).toFixed(2) + ' GB';
  if (n >= 1e6) return (n / 1e6).toFixed(1) + ' MB';
  if (n >= 1e3) return (n / 1e3).toFixed(1) + ' KB';
  return n + ' B';
}

async function loadLanguage(lang) {
  currentLang = (lang === 'en-us') ? 'en-us' : 'ko-kr';
  localStorage.setItem('lais_lang', currentLang);
  try {
    const r = await fetch('/api/locales/' + currentLang);
    if (r.ok) uiStrings = {...FALLBACK_EN, ...(await r.json())};
  } catch {}
  document.documentElement.lang = currentLang === 'ko-kr' ? 'ko-KR' : 'en-US';
  document.title = tUi('app.title');
  document.querySelectorAll('[data-i18n]').forEach(el => { el.textContent = tUi(el.dataset.i18n); });
  for (const attr of ['placeholder', 'title']) {
    document.querySelectorAll('[data-i18n-' + attr + ']').forEach(el => {
      el.setAttribute(attr, tUi(el.getAttribute('data-i18n-' + attr)));
    });
  }
  document.getElementById('languageSelect').value = currentLang;
  if (currentSettings && currentSettings.resolved_python_executable) {
    document.getElementById('pythonPathInput').placeholder = currentSettings.resolved_python_executable;
  }
  if (currentSettings && currentSettings.resolved_ffmpeg_executable) {
    document.getElementById('ffmpegPathInput').placeholder = currentSettings.resolved_ffmpeg_executable;
  }
  updateModeIndicator();
  updateSecretModeUI();
  if (!currentMessages.length) renderMessages();
}

function setTheme(theme) {
  const t = theme === 'light' ? 'light' : 'dark';
  document.documentElement.setAttribute('data-theme', t);
  localStorage.setItem('lais_theme', t);
  document.getElementById('themeDarkBtn').classList.toggle('primary', t === 'dark');
  document.getElementById('themeLightBtn').classList.toggle('primary', t === 'light');
}

let isUncensored = localStorage.getItem('lais_uncensored') === '1';
let isSecretMode = false;
let secretSessionId = '';

function updateSecretModeUI() {
  const btn = document.getElementById('secretModeBtn');
  const banner = document.getElementById('secretBanner');
  if (btn) {
    btn.textContent = tUi(isSecretMode ? 'secret.btn_on' : 'secret.btn');
    btn.className = 'mode-btn ' + (isSecretMode ? 'secret-active' : 'standard');
    btn.setAttribute('aria-pressed', isSecretMode ? 'true' : 'false');
    btn.title = tUi('secret.tooltip');
  }
)LAIS_HTML",
            R"LAIS_HTML(  if (banner) banner.classList.toggle('hidden', !isSecretMode);
}

function enterSecretMode() {
  if (isBusy || isSecretMode) return;
  isSecretMode = true;
  secretSessionId = 'sec_' + Date.now() + '_' + Math.random().toString(36).slice(2, 8);
  currentChatId = '';
  currentMessages = [];
  updateSecretModeUI();
  renderMessages();
  refreshChats();
}

async function requestExitSecretMode(afterExit) {
  if (!isSecretMode) {
    if (afterExit) afterExit();
    return true;
  }
  if (isBusy) return false;
  const ok = await showConfirmModal({
    title: tUi('secret.exit_title'),
    message: tUi('secret.exit_confirm'),
    confirmLabel: tUi('secret.exit_ok'),
    danger: true
  });
  if (!ok) return false;
  const sid = secretSessionId;
  try {
    await fetch('/api/secret/purge', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({ session_id: sid })
    });
  } catch {}
  isSecretMode = false;
  secretSessionId = '';
  currentChatId = '';
  currentMessages = [];
  updateSecretModeUI();
  renderMessages();
  showToast(tUi('secret.purged'));
  refreshChats();
  if (afterExit) afterExit();
  return true;
}

window.addEventListener('beforeunload', (e) => {
  if (isSecretMode && currentMessages.length > 0) {
    e.preventDefault();
    e.returnValue = tUi('secret.exit_confirm');
  }
});
function updateModeIndicator() {
  const btn = document.getElementById('modeToggleBtn');
  if (btn) {
    btn.textContent = tUi(isUncensored ? 'mode.uncensored' : 'mode.standard');
    btn.className = 'mode-btn ' + (isUncensored ? 'uncensored' : 'standard');
    btn.setAttribute('aria-pressed', isUncensored ? 'true' : 'false');
    btn.title = tUi('mode.tooltip');
  }
  const stdBtn = document.getElementById('modeStandardBtn');
  const uncBtn = document.getElementById('modeUncensoredBtn');
  if (stdBtn) stdBtn.className = isUncensored ? '' : 'primary';
  if (uncBtn) uncBtn.className = isUncensored ? 'danger' : '';
}
async function setUncensoredMode(val, persist = true) {
  isUncensored = !!val;
  localStorage.setItem('lais_uncensored', isUncensored ? '1' : '0');
  updateModeIndicator();
  if (persist) {
    try {
      await fetch('/api/settings', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({ default_uncensored: isUncensored })
      });
    } catch {}
  }
}

// Lightweight safe Markdown renderer with code copy buttons
function renderMarkdown(md) {
  const src = String(md || '');
  const parts = src.split(/```([a-zA-Z0-9_+-]*)\n([\s\S]*?)```/g);
  let out = '';
  for (let i = 0; i < parts.length; i += 3) {
    const text = parts[i] || '';
    if (text) {
      let h = escHtml(text);
      h = h.replace(/^### (.+)$/gm, '<h3>$1</h3>');
      h = h.replace(/^## (.+)$/gm, '<h2>$1</h2>');
      h = h.replace(/^# (.+)$/gm, '<h1>$1</h1>');
      h = h.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
      h = h.replace(/`([^`\n]+)`/g, '<code class="inline-code">$1</code>');
      h = h.replace(/\[([^\]]+)\]\((https?:\/\/[^\s)]+)\)/g, '<a href="$2" target="_blank" rel="noopener" style="color:var(--accent)">$1</a>');
      const paras = h.split(/\n{2,}/).map(p => {
        const trimmed = p.trim();
        if (!trimmed) return '';
        if (/^<h[1-3]>/.test(trimmed)) return trimmed;
        return '<p>' + trimmed.replace(/\n/g, '<br>') + '</p>';
      }).join('');
      out += paras;
    }
    if (i + 2 < parts.length) {
      const lang = escHtml(parts[i + 1] || 'code');
      const code = parts[i + 2] || '';
      const encoded = encodeURIComponent(code);
      out += '<div class="code-block"><div class="code-head"><span>' + lang +
        '</span><button class="ghost" style="padding:2px 7px;font-size:11px" onclick="copyEncodedCode(this,\'' + encoded + '\')">' +
        escHtml(tUi('copy.result')) + '</button></div><pre>' + escHtml(code) + '</pre></div>';
    }
  }
  return out;
}
window.copyEncodedCode = function(btn, enc) {
  navigator.clipboard?.writeText(decodeURIComponent(enc)).then(() => {
    btn.textContent = tUi('copy.done');
    setTimeout(() => btn.textContent = tUi('copy.result'), 1500);
  });
};

function renderMessages() {
  const box = document.getElementById('messagesInner');
  box.innerHTML = '';
  if (!currentMessages.length) {
    box.innerHTML = `<div class="welcome-card">
      <h2>${escHtml(tUi('welcome.title'))}</h2>
      <p>${escHtml(tUi('welcome.models'))}</p>
      <p>${escHtml(tUi('welcome.tools'))}</p>
      <p style="color:var(--text-faint);font-size:12.5px">${escHtml(tUi('welcome.language'))}</p>
    </div>`;
    return;
  }
  const frag = document.createDocumentFragment();
  currentMessages.forEach((m, idx) => {
    const wrap = document.createElement('div');
    wrap.className = 'msg ' + (m.role === 'user' ? 'user' : 'assistant');
    const bubble = document.createElement('div');
    bubble.className = 'msg-bubble';

    if (m.role === 'assistant') {
      // Faint engine / routing details
      const metaBits = [];
      const eng = m.selected_model || m.engine || '';
      const tierTxt = m.selected_tier || m.tier || '';
      const routeTxt = m.routing_reason || m.route || '';
      if (eng) metaBits.push(eng);
      if (tierTxt) metaBits.push(tierTxt);
      if (routeTxt) metaBits.push(routeTxt);
      if (metaBits.length) {
        const meta = document.createElement('div');
        meta.className = 'msg-meta';
        meta.innerHTML = metaBits.map(x => `<span>${escHtml(x)}</span>`).join('<span class="meta-sep">·</span>');
        bubble.appendChild(meta);
      }
      const mUrl = m.media_url || m.url || '';
      const mKind = m.kind || m.media_type || '';
      const isMediaMsg = (mKind === 'image' || mKind === 'video' || mKind === 'audio');
      let displayContent = m.content || '';
      let effectiveThinking = (m.thinking || '').trim();
      // Backward compatibility: move legacy inline translated prompt into collapsible details
      const legacyMarker = '\n[Auto-Translated English Prompt]: ';
      const legacyIdx = displayContent.indexOf(legacyMarker);
      if (legacyIdx !== -1) {
        const extracted = displayContent.slice(legacyIdx + 1).trim();
        displayContent = displayContent.slice(0, legacyIdx).trim();
        effectiveThinking = effectiveThinking ? (effectiveThinking + '\n' + extracted) : extracted;
      }
      // Faint collapsible reasoning / Python trace / media prompt details
      if (effectiveThinking) {
        const det = document.createElement('details');
        det.className = 'think-box' + (isMediaMsg ? ' media-prompt-box' : '');
        const sumLabel = tUi(isMediaMsg ? 'media.prompt_details' : 'thinking.show');
        det.innerHTML = `<summary>${escHtml(sumLabel)}</summary><div class="think-content">${escHtml(effectiveThinking)}</div>`;
        bubble.appendChild(det);
      }
      if (displayContent) {
        const body = document.createElement('div');
        body.className = 'msg-body';
        body.innerHTML = renderMarkdown(displayContent);
        bubble.appendChild(body);
      }

      const dlUrl = m.download_url || '';
      if (mUrl || (dlUrl && !dlUrl.includes('/response_'))) {
        const media = document.createElement('div');
        media.className = 'msg-media';
        const targetUrl = mUrl || dlUrl;
        const fname = (targetUrl.split('?')[0].split('/').pop()) || 'output';
        if (mUrl && mKind === 'image') media.innerHTML = `<img src="${escHtml(mUrl)}" alt="" loading="lazy" decoding="async">`;
        else if (mUrl && mKind === 'video') media.innerHTML = `<video src="${escHtml(mUrl)}" controls preload="metadata"></video>`;
        else if (mUrl && mKind === 'audio') media.innerHTML = `<audio src="${escHtml(mUrl)}" controls preload="metadata"></audio>`;
        media.innerHTML += `<a href="${escHtml(dlUrl || mUrl)}" download="${escHtml(fname)}" style="font-size:12px;color:var(--accent)">${escHtml(tUi('download.file', {name: fname}))}</a>`;
        bubble.appendChild(media);
      }
      if (m.missing_runtime === 'ffmpeg' || m.missing_runtime === 'python') {
        const rt = m.missing_runtime;
        const boxRt = document.createElement('div');
        boxRt.className = 'runtime-prompt';
        const titleRt = document.createElement('div');
        titleRt.className = 'runtime-prompt-title';
        titleRt.textContent = tUi(rt === 'ffmpeg' ? 'runtime.missing_ffmpeg_title' : 'runtime.missing_python_title');
        const rowRt = document.createElement('div');
        rowRt.className = 'inline-row';
        const instBtn = document.createElement('button');
        instBtn.className = 'primary';
        instBtn.textContent = tUi(rt === 'ffmpeg' ? 'runtime.install_ffmpeg_retry' : 'runtime.install_python_retry');
        instBtn.onclick = () => installRuntimeAndRetry(rt, instBtn);
        const setBtn = document.createElement('button');
        setBtn.textContent = tUi('runtime.open_settings');
        setBtn.onclick = () => openSettingsTab('python');
        rowRt.appendChild(instBtn);
        rowRt.appendChild(setBtn);
        boxRt.appendChild(titleRt);
        boxRt.appendChild(rowRt);
        bubble.appendChild(boxRt);
      }
    } else {
      const uAtt = m.attached_name || m.attachment_name || '';
      if (uAtt) {
        const chip = document.createElement('div');
        chip.className = 'attach-chip';
        chip.textContent = tUi('attachment.badge', {name: uAtt});
        bubble.appendChild(chip);
      }
      const nextMsg = currentMessages[idx + 1];
      const uKind = m.kind || (nextMsg && nextMsg.role === 'assistant' && ['image', 'video', 'audio'].includes(nextMsg.kind) ? nextMsg.kind : '');
      if (uKind === 'image' || uKind === 'video' || uKind === 'audio') {
        const hdr = document.createElement('div');
        hdr.className = 'prompt-header';
        hdr.textContent = tUi('media.req_' + uKind);
        bubble.appendChild(hdr);
        const rawPrompt = (m.content || '').trim();
        if (rawPrompt) {
          const singleLine = rawPrompt.replace(/\s+/g, ' ');
          const preview = singleLine.length > 46 ? singleLine.slice(0, 46) + '…' : singleLine;
          const det = document.createElement('details');
          det.className = 'think-box prompt-box';
          det.innerHTML = `<summary><span>${escHtml(tUi('media.prompt_show'))}</span><span class="meta-sep">·</span><span class="prompt-preview">${escHtml(preview)}</span></summary><div class="think-content">${escHtml(rawPrompt)}</div>`;
          bubble.appendChild(det);
        }
      } else {
        const body = document.createElement('div');
        body.className = 'msg-body';
        body.style.whiteSpace = 'pre-wrap';
        body.textContent = m.content || '';
        bubble.appendChild(body);
      }
    }

    wrap.appendChild(bubble);

    const actions = document.createElement('div');
    actions.className = 'msg-actions';
    const copyBtn = document.createElement('button');
    copyBtn.textContent = tUi(m.role === 'user' ? 'copy.prompt' : 'copy.result');
    copyBtn.onclick = () => {
      navigator.clipboard?.writeText(m.content || '').then(() => {
        copyBtn.textContent = tUi('copy.done');
        setTimeout(() => copyBtn.textContent = tUi(m.role === 'user' ? 'copy.prompt' : 'copy.result'), 1400);
      });
    };
    actions.appendChild(copyBtn);

    if (currentChatId) {
      const branchBtn = document.createElement('button');
)LAIS_HTML",
            R"LAIS_HTML(      branchBtn.textContent = tUi('branch.here');
      branchBtn.onclick = () => branchChat(idx, false);
      actions.appendChild(branchBtn);
      if (m.role === 'user') {
        const editBtn = document.createElement('button');
        editBtn.textContent = tUi('branch.edit');
        editBtn.onclick = () => branchChat(idx, true);
        actions.appendChild(editBtn);
      }
    }
    wrap.appendChild(actions);
    frag.appendChild(wrap);
  });
  box.appendChild(frag);
  const sc = document.getElementById('messagesScroll');
  sc.scrollTop = sc.scrollHeight;
}

let activeConfirmResolve = null;
function showConfirmModal(opts = {}) {
  return new Promise((resolve) => {
    if (activeConfirmResolve) {
      const prev = activeConfirmResolve;
      activeConfirmResolve = null;
      prev(false);
    }
    const modal = document.getElementById('confirmModal');
    const titleEl = document.getElementById('confirmTitle');
    const msgEl = document.getElementById('confirmMessage');
    const okBtn = document.getElementById('confirmOkBtn');
    const cancelBtn = document.getElementById('confirmCancelBtn');
    const closeBtn = document.getElementById('confirmCloseBtn');

    titleEl.textContent = opts.title || tUi('confirm.title');
    msgEl.textContent = opts.message || '';
    cancelBtn.textContent = opts.cancelLabel || tUi('confirm.cancel');
    okBtn.textContent = opts.confirmLabel || tUi('confirm.ok');
    okBtn.className = opts.danger === false ? 'primary' : 'danger';

    const finish = (val) => {
      modal.classList.remove('open');
      document.removeEventListener('keydown', onKey);
      modal.onclick = null;
      okBtn.onclick = null;
      cancelBtn.onclick = null;
      closeBtn.onclick = null;
      if (activeConfirmResolve === finish) activeConfirmResolve = null;
      resolve(val);
    };
    const onKey = (e) => {
      if (e.key === 'Escape') { e.preventDefault(); finish(false); }
      else if (e.key === 'Enter') { e.preventDefault(); finish(true); }
    };

    activeConfirmResolve = finish;
    okBtn.onclick = () => finish(true);
    cancelBtn.onclick = () => finish(false);
    closeBtn.onclick = () => finish(false);
    modal.onclick = (e) => { if (e.target === modal) finish(false); };
    document.addEventListener('keydown', onKey);
    modal.classList.add('open');
    cancelBtn.focus();
  });
}

let cachedChatList = [];
let genQueue = [];
let queuePaused = false;
let queueCollapsed = false;
let queueSeq = 0;

function getMaxConcurrent() {
  return (currentSettings && currentSettings.experimental_parallel_exec) ? 2 : 1;
}

function getChatTitleById(chatId, fallback) {
  if (!chatId) return fallback || tUi('chats.new');
  const found = cachedChatList.find(c => c.id === chatId);
  return (found && found.title) ? found.title : (fallback || chatId);
}

function closeChatContextMenu() {
  const menu = document.getElementById('chatContextMenu');
  if (menu) { menu.classList.add('hidden'); menu.innerHTML = ''; }
}
document.addEventListener('click', (ev) => {
  const menu = document.getElementById('chatContextMenu');
  if (menu && !menu.classList.contains('hidden') && !menu.contains(ev.target) && !ev.target.closest('.chat-item-more')) {
    closeChatContextMenu();
  }
});

function showRenameModal(chatObj) {
  return new Promise(resolve => {
    const modal = document.getElementById('renameModal');
    const inp = document.getElementById('renameInput');
    const saveBtn = document.getElementById('renameSaveBtn');
    const cancelBtn = document.getElementById('renameCancelBtn');
    const closeBtn = document.getElementById('renameCloseBtn');
    inp.value = chatObj.title || '';
    modal.classList.add('open');
    setTimeout(() => { inp.focus(); inp.select(); }, 30);
    const cleanup = (val) => {
      modal.classList.remove('open');
      saveBtn.onclick = null; cancelBtn.onclick = null; closeBtn.onclick = null;
      inp.onkeydown = null;
      resolve(val);
    };
    const submit = () => {
      const v = inp.value.trim();
      if (!v) return;
      cleanup(v);
    };
    saveBtn.onclick = submit;
    cancelBtn.onclick = () => cleanup(null);
    closeBtn.onclick = () => cleanup(null);
    inp.onkeydown = (e) => {
      if (e.key === 'Enter') { e.preventDefault(); submit(); }
      else if (e.key === 'Escape') { e.preventDefault(); cleanup(null); }
    };
  });
}

function openChatContextMenu(anchorBtn, c) {
  const menu = document.getElementById('chatContextMenu');
  const rect = anchorBtn.getBoundingClientRect();
  menu.innerHTML = '';

  const renBtn = document.createElement('button');
  renBtn.type = 'button';
  renBtn.textContent = tUi('chats.rename');
  renBtn.onclick = async () => {
    closeChatContextMenu();
    const newTitle = await showRenameModal(c);
    if (!newTitle || newTitle === c.title) return;
    const r = await fetch('/api/chats/rename', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({ chat_id: c.id, title: newTitle })
    });
    if (r.ok) {
      genQueue.forEach(j => { if (j.chatId === c.id) j.chatTitle = newTitle; });
      renderQueueBar();
      showToast(tUi('chats.renamed'));
      refreshChats();
    }
  };

  const delBtn = document.createElement('button');
  delBtn.type = 'button';
  delBtn.className = 'danger-item';
  delBtn.textContent = '🗑 ' + tUi('chats.delete');
  delBtn.onclick = async () => {
    closeChatContextMenu();
    if (genQueue.some(j => j.chatId === c.id && j.status === 'running')) {
      showToast(tUi('chats.delete_busy'));
      return;
    }
    const ok = await showConfirmModal({
      title: tUi('chats.confirm_delete_title'),
      message: tUi('chats.confirm_delete', { title: c.title || c.id }),
      confirmLabel: tUi('confirm.delete'),
      danger: true
    });
    if (!ok) return;
    // Cancel any queued jobs for this deleted chat
    genQueue = genQueue.filter(j => j.chatId !== c.id);
    renderQueueBar();
    const res = await fetch('/api/chats/' + encodeURIComponent(c.id), { method: 'DELETE' });
    if (res.ok && currentChatId === c.id) {
      currentChatId = '';
      currentMessages = [];
      renderMessages();
    }
    refreshChats();
  };

  menu.appendChild(renBtn);
  menu.appendChild(delBtn);
  menu.classList.remove('hidden');
  const left = Math.min(window.innerWidth - 165, Math.max(8, rect.right - 148));
  const top = Math.min(window.innerHeight - 96, rect.bottom + 4);
  menu.style.left = left + 'px';
  menu.style.top = top + 'px';
}

let refreshChatsSeq = 0;
async function refreshChats() {
  const seq = ++refreshChatsSeq;
  try {
    const r = await fetch('/api/chats');
    if (!r.ok || seq !== refreshChatsSeq) return;
    const data = await r.json();
    if (seq !== refreshChatsSeq) return;
    const list = document.getElementById('chatList');
    list.innerHTML = '';
    const chats = data.chats || [];
    cachedChatList = chats;
    if (!chats.length) {
      list.innerHTML = `<div class="chats-empty">${escHtml(tUi('chats.empty'))}</div>`;
      return;
    }
    const frag = document.createDocumentFragment();
    chats.forEach(c => {
      const el = document.createElement('div');
      el.className = 'chat-item' + (c.id === currentChatId ? ' active' : '');
      const hasJob = genQueue.some(j => j.chatId === c.id && (j.status === 'running' || j.status === 'queued'));
      const title = document.createElement('span');
      title.className = 'chat-item-title';
      title.textContent = (hasJob ? '⏳ ' : '') + (c.title || c.id);
      title.title = tUi('chats.count', {title: c.title || c.id, count: c.message_count ?? c.count ?? 0});
      const more = document.createElement('button');
      more.type = 'button';
      more.className = 'chat-item-more';
      more.textContent = '⋮';
      more.title = tUi('chats.menu_tooltip');
      more.onclick = (ev) => {
        ev.stopPropagation();
        openChatContextMenu(more, c);
      };
      el.onclick = () => openChat(c.id);
      el.appendChild(title);
      el.appendChild(more);
      frag.appendChild(el);
    });
    list.appendChild(frag);
  } catch {}
}

async function openChat(id) {
  closeChatContextMenu();
  if (isSecretMode) {
    const left = await requestExitSecretMode();
    if (!left) return;
  }
  try {
    const r = await fetch('/api/chats/' + encodeURIComponent(id));
    if (!r.ok) return;
    const data = await r.json();
    currentChatId = data.id || id;
    currentMessages = (data.messages || []).slice();
    // Re-attach any active or queued job bubbles for this chat so live progress is visible
    genQueue.forEach(j => {
      if (!j.isSecret && j.chatId === currentChatId && (j.status === 'running' || j.status === 'queued')) {
        currentMessages.push(j.userMsg);
        currentMessages.push(j.asstMsg);
      }
    });
    renderMessages();
    updateBusyIndicators();
    refreshChats();
  } catch {}
}

async function branchChat(idx, editBefore) {
  if (!currentChatId) return;
  const r = await fetch('/api/chats/branch', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({ source_chat_id: currentChatId, message_index: editBefore ? Math.max(-1, idx - 1) : idx })
  });
  if (!r.ok) return;
  const data = await r.json();
  const prevPrompt = editBefore && currentMessages[idx] ? currentMessages[idx].content : '';
  await openChat(data.id);
  if (editBefore && prevPrompt) {
    document.getElementById('promptInput').value = prevPrompt;
    document.getElementById('promptInput').focus();
  }
}

function updateBusyIndicators() {
  const runningCount = genQueue.filter(j => j.status === 'running').length;
  const queuedCount = genQueue.filter(j => j.status === 'queued').length;
  isBusy = runningCount > 0;
  const activeHere = genQueue.find(j => j.status === 'running' && (j.isSecret ? isSecretMode : (!isSecretMode && j.chatId === currentChatId)));
  // Always keep sendBtn enabled so users can enqueue new prompts anytime; show stopBtn if this chat has a running job
  document.getElementById('sendBtn').classList.remove('hidden');
  document.getElementById('stopBtn').classList.toggle('hidden', !activeHere);
  currentRequestId = activeHere ? activeHere.requestId : '';
  const stEl = document.getElementById('statusText');
  if (runningCount > 0) {
    stEl.textContent = tUi('status.routing') + (queuedCount > 0 ? ` (+${queuedCount})` : '');
  } else if (queuedCount > 0 && queuePaused) {
    stEl.textContent = tUi('queue.paused') + ` (${queuedCount})`;
  } else {
    stEl.textContent = tUi('status.idle');
  }
}
function setBusy(busy) {
  isBusy = busy;
  updateBusyIndicators();
}

function renderQueueBar() {
  const bar = document.getElementById('queueBar');
  const list = document.getElementById('queueList');
  const badge = document.getElementById('queueCountBadge');
  const parBadge = document.getElementById('queueParallelBadge');
  const pauseBtn = document.getElementById('queuePauseBtn');
  const chev = document.getElementById('queueChevron');

  if (!genQueue.length) {
    bar.classList.add('hidden');
    updateBusyIndicators();
    return;
  }
  bar.classList.remove('hidden');
  const runningCnt = genQueue.filter(j => j.status === 'running').length;
  const queuedCnt = genQueue.filter(j => j.status === 'queued').length;
  badge.textContent = `${tUi('queue.running')} ${runningCnt} · ${tUi('queue.queued')} ${queuedCnt}`;
)LAIS_HTML",
            R"LAIS_HTML(  parBadge.classList.toggle('hidden', !(currentSettings && currentSettings.experimental_parallel_exec));
  pauseBtn.textContent = queuePaused ? tUi('queue.resume') : tUi('queue.pause');
  chev.textContent = queueCollapsed ? '▸' : '▾';
  list.classList.toggle('hidden', queueCollapsed);

  list.innerHTML = '';
  const frag = document.createDocumentFragment();
  genQueue.forEach(job => {
    const row = document.createElement('div');
    row.className = 'queue-item';
    const pillCls = job.status === 'running' ? 'running' : (queuePaused ? 'paused' : 'queued');
    const pillTxt = job.status === 'running' ? tUi('queue.running') : (queuePaused ? tUi('queue.paused') : tUi('queue.queued'));
    const taskIcon = job.task === 'image' ? '🎨' : job.task === 'video' ? '🎬' : job.task === 'music' ? '🎵' : job.task === 'coder' ? '💻' : '💬';
    row.innerHTML = `<div class="queue-item-info">
      <span class="queue-pill ${pillCls}">${escHtml(pillTxt)}</span>
      <span>${taskIcon}</span>
      <span class="queue-item-chat" title="${escHtml(job.chatTitle)}">${escHtml(job.chatTitle)}</span>
      <span class="queue-item-text">${escHtml(job.prompt)}</span>
    </div>`;
    const cancelBtn = document.createElement('button');
    cancelBtn.type = 'button';
    cancelBtn.className = 'ghost';
    cancelBtn.style.padding = '2px 7px';
    cancelBtn.style.fontSize = '11px';
    cancelBtn.textContent = '✕ ' + tUi('queue.cancel_item');
    cancelBtn.onclick = (ev) => { ev.stopPropagation(); cancelQueueJob(job.id); };
    row.appendChild(cancelBtn);
    frag.appendChild(row);
  });
  list.appendChild(frag);
  updateBusyIndicators();
}

async function cancelQueueJob(jobId) {
  const idx = genQueue.findIndex(j => j.id === jobId);
  if (idx < 0) return;
  const job = genQueue[idx];
  job.cancelled = true;
  if (job.status === 'running') {
    await fetch('/api/generation/stop', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({ request_id: job.requestId })
    }).catch(() => {});
    showToast(tUi('request.stopped'));
  } else {
    genQueue.splice(idx, 1);
    job.asstMsg.content = tUi('queue.cancelled_msg');
    job.asstMsg.engine = 'error';
    if ((job.isSecret && isSecretMode) || (!job.isSecret && !isSecretMode && job.chatId === currentChatId)) {
      renderMessages();
    }
    renderQueueBar();
    refreshChats();
  }
}

async function runQueuedJob(job) {
  job.status = 'running';
  job.asstMsg.content = tUi('request.pending');
  if ((job.isSecret && isSecretMode) || (!job.isSecret && !isSecretMode && job.chatId === currentChatId)) {
    renderMessages();
  }
  renderQueueBar();
  refreshChats();

  try {
    const r = await fetch(job.url, {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify(job.payload)
    });
    const data = await r.json();
    if (!job.isSecret && data.chat_id) job.chatId = data.chat_id;

    const targetMsg = job.asstMsg;
    if (!r.ok || data.error) {
      targetMsg.content = tUi('request.failed', { error: data.error || r.status });
      targetMsg.engine = 'error';
      if (data.missing_runtime) targetMsg.missing_runtime = data.missing_runtime;
    } else {
      if (data.missing_runtime) targetMsg.missing_runtime = data.missing_runtime;
      const mUrl = data.media_url || data.url || '';
      targetMsg.content = data.reply || data.content || (mUrl ? '' : tUi('request.empty'));
      targetMsg.thinking = data.thinking || '';
      targetMsg.selected_model = data.selected_model || data.engine || '';
      targetMsg.selected_tier = data.selected_tier || data.tier || '';
      targetMsg.routing_reason = data.routing_reason || data.route || '';
      targetMsg.download_url = data.download_url || '';
      if (mUrl) {
        targetMsg.media_url = mUrl;
        targetMsg.kind = data.kind || data.media_type || (job.task === 'image' ? 'image' : job.task === 'video' ? 'video' : job.task === 'music' ? 'audio' : 'file');
      }
    }
  } catch (e) {
    job.asstMsg.content = tUi('request.failed', { error: e.message || e });
    job.asstMsg.engine = 'error';
  } finally {
    const idx = genQueue.findIndex(j => j.id === job.id);
    if (idx >= 0) genQueue.splice(idx, 1);
    if ((job.isSecret && isSecretMode) || (!job.isSecret && !isSecretMode && job.chatId === currentChatId)) {
      renderMessages();
    }
    renderQueueBar();
    refreshChats();
    processQueue();
  }
}

function processQueue() {
  if (queuePaused) { renderQueueBar(); return; }
  const maxConc = getMaxConcurrent();
  while (genQueue.filter(j => j.status === 'running').length < maxConc) {
    const next = genQueue.find(j => j.status === 'queued' && !j.cancelled);
    if (!next) break;
    runQueuedJob(next);
  }
  renderQueueBar();
}

function handleFileSelect(file) {
  if (!file) return;
  const isImg = file.type && file.type.startsWith('image/');
  const lower = file.name.toLowerCase();
  const isText = !isImg && /\.(txt|md|py|cpp|hpp|c|h|js|ts|tsx|jsx|json|yaml|yml|toml|ini|cfg|csv|tsv|html|css|sh|bat|sql|xml|log|java|rs|go|rb|php)$/i.test(lower);
  const reader = new FileReader();
  if (isImg) {
    reader.onload = () => {
      const res = String(reader.result || '');
      attachedFile = { name: file.name, isImage: true, isBinary: false, data: res.includes(',') ? res.split(',')[1] : res };
      renderAttachment();
    };
    reader.readAsDataURL(file);
  } else if (isText && file.size < 256 * 1024) {
    reader.onload = () => {
      attachedFile = { name: file.name, isImage: false, isBinary: false, data: String(reader.result || '') };
      renderAttachment();
    };
    reader.readAsText(file);
  } else {
    reader.onload = () => {
      const res = String(reader.result || '');
      attachedFile = { name: file.name, isImage: false, isBinary: true, data: res.includes(',') ? res.split(',')[1] : res };
      renderAttachment();
    };
    reader.readAsDataURL(file);
  }
}

function renderAttachment() {
  const el = document.getElementById('attachmentPreview');
  if (!attachedFile) { el.classList.add('hidden'); el.innerHTML = ''; return; }
  el.classList.remove('hidden');
  el.innerHTML = `<span class="attach-chip">${escHtml(attachedFile.name)} <button class="ghost" style="padding:0 4px;font-size:11px" onclick="clearAttachment()">✕</button></span>`;
}
window.clearAttachment = function() {
  attachedFile = null;
  document.getElementById('fileInput').value = '';
  renderAttachment();
};

async function sendPrompt() {
  const input = document.getElementById('promptInput');
  let prompt = input.value.trim();
  if (!prompt && !attachedFile) return;
  if (!prompt && attachedFile) {
    prompt = tUi(attachedFile.isImage ? 'prompt.analyze_image' : 'prompt.analyze_file');
  }
  const task = document.getElementById('taskSelect').value;
  const tier = document.getElementById('tierSelect').value;
  const uncensored = isUncensored;
  const reasoning = document.getElementById('reasoningToggle').checked;
  const pythonExec = document.getElementById('pythonExecToggle').checked;
  const webSearch = document.getElementById('searchToggle').checked;
  const durationSec = Number(document.getElementById('videoDurationSelect').value || 30);

  const att = attachedFile;
  lastRequestSnapshot = { prompt, task, tier, uncensored, reasoning, pythonExec, webSearch, durationSec, att };
  input.value = '';
  input.style.height = 'auto';
  clearAttachment();

  const targetSecret = isSecretMode;
  const targetSecretSid = targetSecret ? secretSessionId : '';
  let targetChatId = targetSecret ? '' : currentChatId;

  if (!targetSecret && !targetChatId) {
    try {
      const cr = await fetch('/api/chats/create', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({ title: prompt })
      });
      if (cr.ok) {
        const cd = await cr.json();
        if (cd.ok && cd.id) {
          targetChatId = cd.id;
          currentChatId = cd.id;
          refreshChats();
        }
      }
    } catch {}
  }

  const mediaKind = task === 'image' ? 'image' : (task === 'video' ? 'video' : (task === 'music' ? 'audio' : ''));
  const willWait = queuePaused || (genQueue.filter(j => j.status === 'running').length >= getMaxConcurrent());
  const userMsg = { role: 'user', content: prompt, attachment_name: att ? att.name : '', kind: mediaKind };
  const asstMsg = { role: 'assistant', content: willWait ? tUi('queue.pending_wait') : tUi('request.pending'), engine: '', thinking: '', kind: mediaKind };

  const secretHistory = targetSecret
    ? currentMessages.slice(-12).map(m => ({ role: m.role, content: m.content || '' })).filter(m => m.content)
    : undefined;

  currentMessages.push(userMsg);
  currentMessages.push(asstMsg);
  renderMessages();

  const reqId = 'req_' + Date.now() + '_' + Math.random().toString(36).slice(2, 8);
  let url = '/api/chat';
  let payload = {
    request_id: reqId,
    prompt, task_mode: task, tier, uncensored, reasoning,
    python_exec: pythonExec,
    web_search: webSearch,
    chat_id: targetSecret ? '' : targetChatId,
    secret_mode: targetSecret,
    secret_session_id: targetSecretSid
  };
  if (targetSecret && secretHistory && secretHistory.length) payload.history = secretHistory;
  if (att) {
    payload.attached_name = att.name;
    if (att.isImage) payload.image_base64 = att.data;
    else if (att.isBinary) payload.file_base64 = att.data;
    else payload.file_text = att.data;
  }
  if (task === 'image') {
    url = '/api/generate-image';
    payload = { request_id: reqId, prompt, tier, uncensored, chat_id: targetSecret ? '' : targetChatId, secret_mode: targetSecret, secret_session_id: targetSecretSid };
  } else if (task === 'video') {
    url = '/api/generate-video';
    payload = { request_id: reqId, prompt, tier, uncensored, duration_sec: durationSec, chat_id: targetSecret ? '' : targetChatId, secret_mode: targetSecret, secret_session_id: targetSecretSid };
    if (att && att.isImage) payload.image_base64 = att.data;
  } else if (task === 'music') {
    url = '/api/generate-music';
    payload = { request_id: reqId, prompt, tier, uncensored, chat_id: targetSecret ? '' : targetChatId, secret_mode: targetSecret, secret_session_id: targetSecretSid };
  }

  const job = {
    id: ++queueSeq,
    requestId: reqId,
    chatId: targetChatId,
    chatTitle: targetSecret ? tUi('secret.btn') : getChatTitleById(targetChatId, prompt.slice(0, 28)),
    isSecret: targetSecret,
    task,
    prompt,
    url,
    payload,
    status: 'queued',
    cancelled: false,
    userMsg,
    asstMsg
  };
  genQueue.push(job);
  if (willWait) showToast(tUi('queue.enqueued'));
  processQueue();
}

// Telemetry polling (pauses when tab hidden)
async function pollStatus() {
  if (document.hidden) return;
  try {
    const r = await fetch('/api/system-stats');
    if (!r.ok) return;
    const d = await r.json();
    const vramUsed = Number(d.vram_used_mb || 0), vramTot = Number(d.vram_total_mb || 0);
    const dramUsed = Number(d.dram_used_mb || 0), dramTot = Number(d.dram_total_mb || 0);
    const vp = vramTot > 0 ? Math.min(100, Math.round(vramUsed * 100 / vramTot)) : 0;
    const dp = dramTot > 0 ? Math.min(100, Math.round(dramUsed * 100 / dramTot)) : 0;
    const vb = document.getElementById('vramBar');
    vb.style.width = vp + '%';
    vb.className = 'meter-fill' + (vp > 90 ? ' crit' : vp > 75 ? ' warn' : '');
)LAIS_HTML",
            R"LAIS_HTML(    document.getElementById('vramLabel').textContent = vramTot > 0 ? `${(vramUsed/1024).toFixed(1)}/${(vramTot/1024).toFixed(0)}G` : 'CPU';
    const db = document.getElementById('dramBar');
    db.style.width = dp + '%';
    db.className = 'meter-fill' + (dp > 90 ? ' crit' : dp > 75 ? ' warn' : '');
    document.getElementById('dramLabel').textContent = dramTot > 0 ? `${(dramUsed/1024).toFixed(1)}/${(dramTot/1024).toFixed(0)}G` : '-';
  } catch {}
}

// Settings modal logic
async function loadSettings() {
  try {
    const r = await fetch('/api/settings');
    if (!r.ok) return;
    const s = await r.json();
    currentSettings = s;
    document.getElementById('vramOffloadToggle').checked = s.vram_chunk_offload !== false;
    document.getElementById('experimentalParallelToggle').checked = s.experimental_parallel_exec === true;
    renderQueueBar();
    if (typeof s.default_uncensored === 'boolean') setUncensoredMode(s.default_uncensored, false);
    document.getElementById('hfTokenInput').value = s.hf_token || '';
    const pyInput = document.getElementById('pythonPathInput');
    pyInput.value = s.python_executable || '';
    if (s.resolved_python_executable) pyInput.placeholder = s.resolved_python_executable;
    const ffInput = document.getElementById('ffmpegPathInput');
    ffInput.value = s.ffmpeg_executable || '';
    if (s.resolved_ffmpeg_executable) ffInput.placeholder = s.resolved_ffmpeg_executable;
    document.getElementById('pathModelsInput').value = s.custom_models_dir || '';
    document.getElementById('pathModelsInput').placeholder = s.models_dir || '';
    document.getElementById('pathChatsInput').value = s.custom_chats_dir || '';
    document.getElementById('pathChatsInput').placeholder = s.chats_dir || '';
    document.getElementById('pathOutputsInput').value = s.custom_media_out_dir || '';
    document.getElementById('pathOutputsInput').placeholder = s.media_out_dir || '';
    document.getElementById('pathCacheInput').value = s.custom_cache_dir || '';
    document.getElementById('pathCacheInput').placeholder = s.cache_dir || '';
    document.getElementById('pathVenvsInput').value = s.custom_venvs_dir || '';
    document.getElementById('pathVenvsInput').placeholder = s.venvs_dir || '';
    document.getElementById('pathWorkspacesInput').value = s.custom_workspaces_dir || '';
    document.getElementById('pathWorkspacesInput').placeholder = s.workspaces_dir || '';
    document.getElementById('pathMemoryInput').value = s.custom_memory_dir || '';
    document.getElementById('pathMemoryInput').placeholder = s.memory_dir || '';
  } catch {}
}

async function saveSettingsPayload(patch) {
  const r = await fetch('/api/settings', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(patch)
  });
  if (r.ok) {
    showToast(tUi('settings.saved'));
    await loadSettings();
    refreshChats();
  }
}

function openSettingsTab(tabName) {
  document.getElementById('settingsModal').classList.add('open');
  document.querySelectorAll('#settingsTabs .tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === tabName));
  document.querySelectorAll('#settingsModal .tab-pane').forEach(p => p.classList.toggle('active', p.id === 'tab-' + tabName));
  loadSettings();
  if (tabName === 'python') { loadPythonStatus(); loadFfmpegStatus(); }
  if (tabName === 'cache') loadCacheStatus();
  if (tabName === 'memory') loadMemoryStatus();
}

async function installRuntimeAndRetry(rt, btn) {
  if (btn) btn.disabled = true;
  showToast(tUi(rt === 'ffmpeg' ? 'settings.ffmpeg_installing' : 'settings.python_installing'));
  try {
    const ep = rt === 'ffmpeg' ? '/api/ffmpeg/install-portable' : '/api/python/install-portable';
    const r = await fetch(ep, { method: 'POST' });
    const d = await r.json();
    if (!r.ok || !d.ok) {
      showToast(d.error || 'Install failed');
      if (btn) btn.disabled = false;
      return;
    }
    showToast(rt.toUpperCase() + ' OK');
    await loadSettings();
    if (rt === 'ffmpeg') await loadFfmpegStatus(); else await loadPythonStatus();
    if (lastRequestSnapshot && !isBusy) {
      const snap = lastRequestSnapshot;
      document.getElementById('promptInput').value = snap.prompt;
      document.getElementById('taskSelect').value = snap.task;
      if (typeof snap.uncensored === 'boolean') setUncensoredMode(snap.uncensored, false);
      document.getElementById('videoDurationWrap').classList.toggle('hidden', snap.task !== 'video');
      document.getElementById('videoDurationSelect').value = String(snap.durationSec || 30);
      attachedFile = snap.att || null;
      renderAttachment();
      sendPrompt();
    }
  } catch (e) {
    showToast(e.message || 'Install error');
    if (btn) btn.disabled = false;
  }
}

async function loadFfmpegStatus() {
  try {
    const r = await fetch('/api/ffmpeg/status');
    if (!r.ok) return;
    const d = await r.json();
    const ok = !!d.available;
    const exe = d.executable_path || '';
    const badge = document.getElementById('ffStatusBadge');
    badge.textContent = ok ? (d.version || 'OK') : 'Not found';
    badge.className = 'badge ' + (ok ? 'ok' : 'warn');
    const tag = d.is_portable ? ' (LAIS Portable)' : (d.is_custom ? ' (Custom)' : '');
    document.getElementById('ffStatusPath').textContent = (exe || '-') + tag;
    if (exe) document.getElementById('ffmpegPathInput').placeholder = exe;
  } catch {}
}

async function loadPythonStatus() {
  try {
    const r = await fetch('/api/python/status');
    if (!r.ok) return;
    const d = await r.json();
    const ok = !!d.available;
    const exe = d.executable_path || '';
    const badge = document.getElementById('pyStatusBadge');
    badge.textContent = ok ? (d.version || 'OK') : 'Not found';
    badge.className = 'badge ' + (ok ? 'ok' : 'warn');
    const tag = d.is_portable ? ' (LAIS Portable)' : (d.is_custom ? ' (Custom)' : '');
    document.getElementById('pyStatusPath').textContent = (exe || '-') + tag;
    if (exe) document.getElementById('pythonPathInput').placeholder = exe;
    const list = document.getElementById('venvList');
    list.innerHTML = '';
    const venvs = d.venvs || [];
    if (!venvs.length) {
      list.innerHTML = '<div class="field-hint">-</div>';
      return;
    }
    const frag = document.createDocumentFragment();
    venvs.forEach(v => {
      const row = document.createElement('div');
      row.className = 'list-item';
      row.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(v.chat_id)}</div><div class="list-item-sub">${fmtMb(v.size_mb)}</div></div>`;
      const btn = document.createElement('button');
      btn.className = 'danger';
      btn.textContent = tUi('models.delete');
      btn.onclick = async () => {
        await fetch('/api/python/clean-venvs', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ chat_id: v.chat_id, include_workspaces: true }) });
        loadPythonStatus();
      };
      row.appendChild(btn);
      frag.appendChild(row);
    });
    list.appendChild(frag);
  } catch {}
}

async function loadCacheStatus() {
  try {
    const r = await fetch('/api/cache/status');
    if (!r.ok) return;
    const d = await r.json();
    const box = document.getElementById('cacheBreakdown');
    box.innerHTML = '';
    const entries = [
      ['Temp / Part', d.tmp_mb],
      ['Hugging Face', d.hf_mb],
      ['pip', d.pip_mb],
      ['VRAM Chunks', d.vram_chunks_mb],
      ['Logs', d.logs_mb],
      ['Total', d.total_mb]
    ];
    entries.forEach(([k, v]) => {
      const row = document.createElement('div');
      row.className = 'list-item';
      row.innerHTML = `<span>${escHtml(k)}</span><strong>${fmtMb(v)}</strong>`;
      box.appendChild(row);
    });
  } catch {}
}

// Models modal + Hugging Face Direct Download
async function loadCatalog() {
  try {
    const r = await fetch('/api/models');
    if (!r.ok) return;
    const d = await r.json();
    const models = d.models || [];
    cachedCatalogModels = models;
    const installed = Number(d.installed_count ?? models.filter(m => m.installed).length);
    const total = Number(d.total_count ?? models.length);
    const diskGb = Number(d.disk_used_gb || 0).toFixed(2);
    document.getElementById('modelsSummary').textContent = tUi('models.summary', { installed, total, disk: diskGb });
    const list = document.getElementById('catalogList');
    list.innerHTML = '';
    const frag = document.createDocumentFragment();
    models.forEach(m => {
      const row = document.createElement('div');
      row.className = 'list-item';
      const safety = m.safety === 'uncensored' ? tUi('models.safety_uncensored') : m.safety === 'standard' ? tUi('models.safety_standard') : tUi('models.safety_universal');
      row.innerHTML = `<div class="list-item-info">
        <div class="list-item-title">${escHtml(m.key || m.filename)} <span class="badge ${m.installed ? 'ok' : ''}">${escHtml(m.installed ? tUi('models.installed') : tUi('models.not_installed'))}</span> <span class="badge">${escHtml(safety)}</span></div>
        <div class="list-item-sub">${escHtml(m.category || '')} · ~${Number(m.approx_gb || 0).toFixed(1)} GB · ${escHtml(m.filename || '')}</div>
      </div>`;
      const act = document.createElement('div');
      act.className = 'inline-row';
      if (m.installed) {
        const del = document.createElement('button');
        del.className = 'danger';
        del.textContent = tUi('models.delete');
        del.onclick = async () => {
          if (!(await showConfirmModal({ title: tUi('models.delete'), message: tUi('models.confirm_delete', { name: m.key || m.filename }), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
          await fetch('/api/models/uninstall', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ selector: m.key }) });
          loadCatalog();
        };
        act.appendChild(del);
      } else {
        const dl = document.createElement('button');
        dl.className = 'primary';
        dl.textContent = tUi('models.download');
        dl.onclick = async () => {
          await fetch('/api/models/install', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ selector: m.key }) });
          startDlPolling();
        };
        act.appendChild(dl);
      }
      row.appendChild(act);
      frag.appendChild(row);
    });
    list.appendChild(frag);
    if (d.active_download && d.active_download.running) startDlPolling();
  } catch {}
}

function startDlPolling() {
  clearInterval(dlPollTimer);
  const poll = async () => {
    try {
      const r = await fetch('/api/models');
      if (!r.ok) return;
      const d = await r.json();
      const p = d.active_download || {};
      const box = document.getElementById('dlProgressBox');
      if (p.running) {
        box.classList.remove('hidden');
        const pct = Number(p.progress_pct || 0);
        document.getElementById('dlProgressFill').style.width = pct + '%';
        document.getElementById('dlProgressText').textContent = `${p.current_filename || p.current_key || ''} · ${pct}% (${fmtMb(p.downloaded_mb)} / ${fmtMb(p.expected_mb)})`;
      } else {
        box.classList.add('hidden');
        clearInterval(dlPollTimer);
        loadCatalog();
        loadModelAssignments();
      }
    } catch {}
  };
  poll();
  dlPollTimer = setInterval(poll, 1200);
}

async function loadModelAssignments() {
)LAIS_HTML",
            R"LAIS_HTML(  try {
    const r = await fetch('/api/models/assignments');
    if (!r.ok) return;
    const d = await r.json();
    const list = document.getElementById('assignList');
    if (!list) return;
    list.innerHTML = '';
    const roles = d.roles || [];
    const avail = d.available_models || [];
    const hfModels = avail.filter(m => m.source === 'huggingface');
    const catModels = avail.filter(m => m.source === 'catalog');
    const frag = document.createDocumentFragment();

    roles.forEach(role => {
      const row = document.createElement('div');
      row.className = 'assign-row';
      const lbl = document.createElement('div');
      lbl.className = 'assign-row-label';
      lbl.innerHTML = `<strong>${escHtml(tUi('models.role_' + role.key))}</strong><span>${escHtml(tUi('models.assign_default_opt'))}: ${escHtml(role.default_label || 'Auto')}</span>`;
      const sel = document.createElement('select');
      sel.dataset.role = role.key;

      const defOpt = document.createElement('option');
      defOpt.value = '';
      defOpt.textContent = `${tUi('models.assign_default_opt')} (${role.default_label || 'Auto'})`;
      sel.appendChild(defOpt);

      if (hfModels.length) {
        const ogHf = document.createElement('optgroup');
        ogHf.label = tUi('models.group_hf');
        hfModels.forEach(m => {
          const opt = document.createElement('option');
          opt.value = m.rel_path;
          opt.textContent = `🤗 ${m.filename} (${m.subdir || 'models'}, ${Number(m.size_gb || 0).toFixed(2)} GB)`;
          ogHf.appendChild(opt);
        });
        sel.appendChild(ogHf);
      }

      if (catModels.length) {
        const ogCat = document.createElement('optgroup');
        ogCat.label = tUi('models.group_catalog');
        catModels.forEach(m => {
          const opt = document.createElement('option');
          opt.value = m.rel_path;
          opt.textContent = `📦 ${m.filename} (${m.subdir || 'models'}, ${Number(m.size_gb || 0).toFixed(2)} GB)`;
          ogCat.appendChild(opt);
        });
        sel.appendChild(ogCat);
      }

      if (role.assigned && !Array.from(sel.options).some(o => o.value === role.assigned)) {
        const curOpt = document.createElement('option');
        curOpt.value = role.assigned;
        curOpt.textContent = role.assigned;
        sel.appendChild(curOpt);
      }
      sel.value = role.assigned || '';
      row.appendChild(lbl);
      row.appendChild(sel);
      frag.appendChild(row);
    });
    list.appendChild(frag);
  } catch {}
}

function buildHfCard(repoId, subText, autoExpand) {
  const card = document.createElement('div');
  card.className = 'hf-card';
  const head = document.createElement('div');
  head.className = 'hf-card-head';
  head.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(repoId)}</div><div class="list-item-sub">${escHtml(subText || '')}</div></div>`;
  const btn = document.createElement('button');
  btn.type = 'button';
  btn.textContent = tUi('models.hf_files_btn');
  const drawer = document.createElement('div');
  drawer.className = 'hf-inline-files hidden';
  drawer.dataset.loaded = '0';

  const toggleDrawer = async () => {
    const isHidden = drawer.classList.contains('hidden');
    if (!isHidden) {
      drawer.classList.add('hidden');
      btn.textContent = tUi('models.hf_files_btn');
      return;
    }
    drawer.classList.remove('hidden');
    btn.textContent = tUi('models.hf_files_hide');
    if (drawer.dataset.loaded === '1') return;
    drawer.innerHTML = '<div class="field-hint">...</div>';
    try {
      const r = await fetch('/api/hf/files?repo=' + encodeURIComponent(repoId));
      const d = await r.json();
      const files = d.files || [];
      drawer.innerHTML = '';
      if (!files.length) {
        drawer.innerHTML = `<div class="field-hint">${escHtml(d.error || tUi('models.hf_empty'))}</div>`;
        return;
      }
      drawer.dataset.loaded = '1';
      const frag = document.createDocumentFragment();
      files.forEach(f => {
        const row = document.createElement('div');
        row.className = 'list-item';
        row.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(f.path)}</div><div class="list-item-sub">${Number(f.size_gb || 0).toFixed(2)} GB</div></div>`;
        const dlBtn = document.createElement('button');
        dlBtn.type = 'button';
        dlBtn.className = 'primary';
        dlBtn.textContent = tUi('models.download');
        dlBtn.onclick = async () => {
          const subdir = document.getElementById('hfSubdirSelect').value || 'hf';
          const dr = await fetch('/api/hf/download', {
            method: 'POST',
            headers: {'Content-Type':'application/json'},
            body: JSON.stringify({ repo: repoId, file: f.path, subdir, url: f.url || '', approx_gb: Number(f.size_gb || 0) })
          });
          const dd = await dr.json();
          showToast(dd.ok ? tUi('models.hf_downloading') : (dd.error || 'Error'));
          if (dd.ok) startDlPolling();
        };
        row.appendChild(dlBtn);
        frag.appendChild(row);
      });
      drawer.appendChild(frag);
    } catch (e) {
      drawer.innerHTML = `<div class="field-hint">${escHtml(e.message)}</div>`;
    }
  };

  btn.onclick = toggleDrawer;
  head.appendChild(btn);
  card.appendChild(head);
  card.appendChild(drawer);
  if (autoExpand) toggleDrawer();
  return card;
}

async function searchHf() {
  const q = document.getElementById('hfSearchInput').value.trim();
  const list = document.getElementById('hfResultsList');
  list.innerHTML = '<div class="field-hint">...</div>';
  if (q.includes('/') && !q.includes(' ')) {
    list.innerHTML = '';
    list.appendChild(buildHfCard(q, 'Direct Hugging Face Repo', true));
    return;
  }
  try {
    const r = await fetch('/api/hf/search?q=' + encodeURIComponent(q));
    const d = await r.json();
    const items = d.results || d.models || [];
    list.innerHTML = '';
    if (!items.length) {
      list.innerHTML = `<div class="field-hint">${escHtml(d.error || tUi('models.hf_empty'))}</div>`;
      return;
    }
    const frag = document.createDocumentFragment();
    items.forEach(item => {
      const sub = `${item.pipeline_tag || ''} · ⬇ ${item.downloads || 0} · ♥ ${item.likes || 0}`;
      frag.appendChild(buildHfCard(item.id, sub, false));
    });
    list.appendChild(frag);
  } catch (e) {
    list.innerHTML = `<div class="field-hint">${escHtml(e.message)}</div>`;
  }
}

// Event bindings
document.getElementById('sendBtn').onclick = sendPrompt;
document.getElementById('stopBtn').onclick = async () => {
  await fetch('/api/generation/stop', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ request_id: currentRequestId }) });
  showToast(tUi('request.stopped'));
};
document.getElementById('promptInput').addEventListener('keydown', ev => {
  if (ev.key === 'Enter' && !ev.shiftKey) { ev.preventDefault(); sendPrompt(); }
});
document.getElementById('promptInput').addEventListener('input', function() {
  this.style.height = 'auto';
  this.style.height = Math.min(180, this.scrollHeight) + 'px';
});
document.getElementById('taskSelect').onchange = function() {
  document.getElementById('videoDurationWrap').classList.toggle('hidden', this.value !== 'video');
};
document.getElementById('chooseFileBtn').onclick = () => document.getElementById('fileInput').click();
document.getElementById('fileInput').onchange = ev => handleFileSelect(ev.target.files[0]);
document.getElementById('newChatBtn').onclick = async () => {
  closeChatContextMenu();
  if (isSecretMode) {
    await requestExitSecretMode();
    return;
  }
  currentChatId = ''; currentMessages = []; renderMessages(); updateBusyIndicators(); refreshChats();
};
document.getElementById('queueHead').onclick = (ev) => {
  if (ev.target.closest('button')) return;
  queueCollapsed = !queueCollapsed;
  renderQueueBar();
};
document.getElementById('queuePauseBtn').onclick = (ev) => {
  ev.stopPropagation();
  queuePaused = !queuePaused;
  if (!queuePaused) processQueue();
  else renderQueueBar();
};
document.getElementById('queueClearBtn').onclick = async (ev) => {
  ev.stopPropagation();
  const snapshot = genQueue.slice();
  for (const j of snapshot) {
    await cancelQueueJob(j.id);
  }
};
document.getElementById('releaseMemBtn').onclick = async () => {
  await fetch('/api/purge-memory', { method: 'POST' });
  showToast('OK');
  pollStatus();
};

// Drag & Drop
window.addEventListener('dragover', ev => { ev.preventDefault(); document.getElementById('dropOverlay').classList.add('visible'); });
window.addEventListener('dragleave', ev => { if (ev.target === document.getElementById('dropOverlay')) document.getElementById('dropOverlay').classList.remove('visible'); });
window.addEventListener('drop', ev => {
  ev.preventDefault();
  document.getElementById('dropOverlay').classList.remove('visible');
  if (ev.dataTransfer && ev.dataTransfer.files && ev.dataTransfer.files[0]) handleFileSelect(ev.dataTransfer.files[0]);
});

// Settings modal controls
document.getElementById('settingsOpenBtn').onclick = () => {
  document.getElementById('settingsModal').classList.add('open');
  loadSettings();
  loadPythonStatus();
  loadFfmpegStatus();
  loadCacheStatus();
  loadMemoryStatus();
};
document.getElementById('settingsCloseBtn').onclick = () => document.getElementById('settingsModal').classList.remove('open');
document.getElementById('settingsTabs').onclick = ev => {
  const btn = ev.target.closest('.tab-btn');
  if (!btn) return;
  document.querySelectorAll('#settingsTabs .tab-btn').forEach(b => b.classList.toggle('active', b === btn));
  document.querySelectorAll('#settingsModal .tab-pane').forEach(p => p.classList.toggle('active', p.id === 'tab-' + btn.dataset.tab));
  if (btn.dataset.tab === 'python') { loadPythonStatus(); loadFfmpegStatus(); }
  if (btn.dataset.tab === 'cache') loadCacheStatus();
    if (btn.dataset.tab === 'memory') loadMemoryStatus();
};
document.getElementById('languageSelect').onchange = ev => loadLanguage(ev.target.value);
document.getElementById('themeDarkBtn').onclick = () => setTheme('dark');
document.getElementById('themeLightBtn').onclick = () => setTheme('light');
document.getElementById('modeToggleBtn').onclick = () => {
  setUncensoredMode(!isUncensored, true);
  showToast(tUi(isUncensored ? 'mode.uncensored' : 'mode.standard'));
};
document.getElementById('modeStandardBtn').onclick = () => setUncensoredMode(false, true);
document.getElementById('modeUncensoredBtn').onclick = () => setUncensoredMode(true, true);
document.getElementById('secretModeBtn').onclick = () => {
  if (isSecretMode) requestExitSecretMode();
  else enterSecretMode();
};
document.getElementById('secretBannerExitBtn').onclick = () => requestExitSecretMode();

async function loadMemoryStatus() {
  try {
    const r = await fetch('/api/memory/status');
    if (!r.ok) return;
    const d = await r.json();
    const stEl = document.getElementById('memoryStatsText');
    const dirEl = document.getElementById('memoryDirText');
    const listEl = document.getElementById('memoryList');
    if (stEl) stEl.textContent = tUi('settings.memory_stats', { count: d.memory_count || 0, web: d.web_knowledge_count || 0, turns: d.dataset_turns || 0, kb: Number(d.total_kb || 0).toFixed(1) }) + (d.last_web_sync_at ? (' · 🌐 ' + d.last_web_sync_at.slice(0, 16).replace('T', ' ')) : '');
)LAIS_HTML",
            R"LAIS_HTML(    if (dirEl) dirEl.textContent = d.memory_dir || '';
    if (!listEl) return;
    listEl.innerHTML = '';
    const items = d.memories || [];
    if (!items.length) {
      listEl.innerHTML = `<div class="field-hint">${escHtml(tUi('settings.memory_empty'))}</div>`;
      return;
    }
    const frag = document.createDocumentFragment();
    items.forEach(m => {
      const row = document.createElement('div');
      row.className = 'list-item';
      const wVal = typeof m.weight === 'number' ? m.weight.toFixed(1) : '1.0';
      const catBadge = (m.category === 'web_knowledge' || m.source === 'web_search') ? '🌐 web_knowledge' : (m.category || 'fact');
      row.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(m.text)}</div><div class="list-item-sub">${escHtml(catBadge)} · w=${wVal} · ${escHtml(m.updated_at || m.created_at || '')}</div></div>`;
      const del = document.createElement('button');
      del.className = 'ghost';
      del.textContent = '✕';
      del.onclick = async () => {
        await fetch('/api/memory/delete', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ id: m.id }) });
        loadMemoryStatus();
      };
      row.appendChild(del);
      frag.appendChild(row);
    });
    listEl.appendChild(frag);
  } catch {}
}

document.getElementById('memoryAddBtn').onclick = async () => {
  const inp = document.getElementById('memoryAddInput');
  const txt = inp.value.trim();
  if (!txt) return;
  const r = await fetch('/api/memory/add', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ text: txt, category: 'user' }) });
  if (r.ok) { inp.value = ''; loadMemoryStatus(); }
};
document.getElementById('memoryWebRefreshBtn').onclick = async () => {
  const inp = document.getElementById('memoryWebTopicInput');
  const btn = document.getElementById('memoryWebRefreshBtn');
  const topic = inp.value.trim();
  if (!topic) return;
  const origLabel = btn.textContent;
  btn.disabled = true;
  btn.textContent = tUi('settings.memory_web_loading');
  try {
    const r = await fetch('/api/memory/web-refresh', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ topic }) });
    const d = await r.json().catch(() => ({}));
    if (r.ok && d.ok) {
      inp.value = '';
      await loadMemoryStatus();
    } else {
      alert(d.error || tUi('settings.memory_web_err'));
    }
  } catch {
    alert(tUi('settings.memory_web_err'));
  } finally {
    btn.disabled = false;
    btn.textContent = origLabel;
  }
};
document.getElementById('memoryOpenFolderBtn').onclick = () => fetch('/api/memory/open-folder', { method: 'POST' });
document.getElementById('memoryClearProfileBtn').onclick = async () => {
  if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('settings.memory_confirm_clear_profile'), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
  await fetch('/api/memory/clear', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ clear_profile: true, clear_finetune_dataset: false }) });
  loadMemoryStatus();
};
document.getElementById('memoryClearDatasetBtn').onclick = async () => {
  if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('settings.memory_confirm_clear_dataset'), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
  await fetch('/api/memory/clear', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ clear_profile: false, clear_finetune_dataset: true }) });
  loadMemoryStatus();
};

document.getElementById('saveGeneralBtn').onclick = async () => {
  await saveSettingsPayload({
    vram_chunk_offload: document.getElementById('vramOffloadToggle').checked,
    experimental_parallel_exec: document.getElementById('experimentalParallelToggle').checked,
    default_uncensored: isUncensored,
    hf_token: document.getElementById('hfTokenInput').value.trim()
  });
  processQueue();
};
document.getElementById('savePathsBtn').onclick = () => saveSettingsPayload({
  custom_models_dir: document.getElementById('pathModelsInput').value.trim(),
  custom_chats_dir: document.getElementById('pathChatsInput').value.trim(),
  custom_media_out_dir: document.getElementById('pathOutputsInput').value.trim(),
  custom_cache_dir: document.getElementById('pathCacheInput').value.trim(),
  custom_venvs_dir: document.getElementById('pathVenvsInput').value.trim(),
  custom_workspaces_dir: document.getElementById('pathWorkspacesInput').value.trim(),
  custom_memory_dir: document.getElementById('pathMemoryInput').value.trim()
});
document.getElementById('savePythonPathBtn').onclick = async () => {
  await saveSettingsPayload({ python_executable: document.getElementById('pythonPathInput').value.trim() });
  loadPythonStatus();
};
document.getElementById('saveFfmpegPathBtn').onclick = async () => {
  await saveSettingsPayload({ ffmpeg_executable: document.getElementById('ffmpegPathInput').value.trim() });
  loadFfmpegStatus();
};
document.getElementById('ffInstallPortableBtn').onclick = async () => {
  const btn = document.getElementById('ffInstallPortableBtn');
  btn.disabled = true;
  showToast(tUi('settings.ffmpeg_installing'));
  try {
    const r = await fetch('/api/ffmpeg/install-portable', { method: 'POST' });
    const d = await r.json();
    showToast(d.ok ? 'FFmpeg OK' : (d.error || 'Error'));
    await loadSettings();
    loadFfmpegStatus();
  } finally { btn.disabled = false; }
};
document.getElementById('pyInstallPortableBtn').onclick = async () => {
  const btn = document.getElementById('pyInstallPortableBtn');
  btn.disabled = true;
  showToast(tUi('settings.python_installing'));
  try {
    const r = await fetch('/api/python/install-portable', { method: 'POST' });
    const d = await r.json();
    showToast(d.ok ? ('Python OK: ' + (d.python || '')) : (d.error || 'Error'));
    loadPythonStatus();
  } finally { btn.disabled = false; }
};
document.getElementById('pyOpenConsoleBtn').onclick = async () => {
  const r = await fetch('/api/python/open-console', {
    method: 'POST',
    headers: {'Content-Type':'application/json'},
    body: JSON.stringify({ chat_id: currentChatId })
  });
  const d = await r.json();
  showToast(d.ok ? 'Console opened' : (d.error || 'Error'));
};
document.getElementById('pipRunBtn').onclick = async () => {
  const args = document.getElementById('pipCmdInput').value.trim();
  if (!args) return;
  const out = document.getElementById('pipConsoleOut');
  out.classList.add('visible');
  out.textContent = 'Running pip ' + args + ' ...';
  const r = await fetch('/api/python/pip', {
    method: 'POST',
    headers: {'Content-Type':'application/json'},
    body: JSON.stringify({ args, chat_id: currentChatId })
  });
  const d = await r.json();
  out.textContent = (d.output || d.error || 'Done');
};
document.getElementById('cleanUnusedVenvsBtn').onclick = async () => {
  if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('settings.python_confirm_clean'), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
  const r = await fetch('/api/python/clean-venvs', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ chat_id: '', include_workspaces: false }) });
  const d = await r.json();
  showToast(`Cleaned ${d.removed_count || 0} (${fmtMb(d.freed_mb || 0)})`);
  loadPythonStatus();
};
document.getElementById('cleanAllVenvsBtn').onclick = async () => {
  if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('settings.python_confirm_clean'), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
  const r = await fetch('/api/python/clean-venvs', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ chat_id: '', include_workspaces: true }) });
  const d = await r.json();
  showToast(`Cleaned ${d.removed_count || 0} (${fmtMb(d.freed_mb || 0)})`);
  loadPythonStatus();
};
document.getElementById('clearCacheBtn').onclick = async () => {
  if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('settings.cache_confirm'), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
  const r = await fetch('/api/cache/clear', { method: 'POST' });
  const d = await r.json();
  showToast(`Freed ${fmtMb(d.freed_mb || 0)}`);
  loadCacheStatus();
};
document.getElementById('refreshCacheBtn').onclick = loadCacheStatus;

// Models modal controls
document.getElementById('modelsOpenBtn').onclick = () => {
  document.getElementById('modelsModal').classList.add('open');
  loadCatalog();
  loadModelAssignments();
};
document.getElementById('modelsCloseBtn').onclick = () => document.getElementById('modelsModal').classList.remove('open');
document.getElementById('modelsRefreshBtn').onclick = () => { loadCatalog(); loadModelAssignments(); };
document.getElementById('saveAssignBtn').onclick = async () => {
  const assignments = {};
  document.querySelectorAll('#assignList select[data-role]').forEach(sel => {
    assignments[sel.dataset.role] = sel.value || '';
  });
  const r = await fetch('/api/models/assignments', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({ assignments })
  });
  if (r.ok) { showToast(tUi('models.assign_saved')); loadModelAssignments(); }
};
document.getElementById('resetAssignBtn').onclick = async () => {
  const r = await fetch('/api/models/assignments', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({ reset: true })
  });
  if (r.ok) { showToast(tUi('models.assign_reset_ok')); loadModelAssignments(); }
};
document.getElementById('modelsOpenFolderBtn').onclick = () => fetch('/api/models/open-folder', { method: 'POST' });
document.getElementById('dlCancelBtn').onclick = () => fetch('/api/models/cancel', { method: 'POST' });
document.getElementById('modelsInstallAllBtn').onclick = async () => {
  await fetch('/api/models/install', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ selector: 'all' }) });
  startDlPolling();
};
document.getElementById('modelsTabs').onclick = ev => {
  const btn = ev.target.closest('.tab-btn');
  if (!btn) return;
  document.querySelectorAll('#modelsTabs .tab-btn').forEach(b => b.classList.toggle('active', b === btn));
  document.querySelectorAll('#modelsModal .tab-pane').forEach(p => p.classList.toggle('active', p.id === 'mtab-' + btn.dataset.tab));
  if (btn.dataset.tab === 'assign') loadModelAssignments();
};
document.getElementById('hfSearchBtn').onclick = searchHf;
document.getElementById('hfSearchInput').addEventListener('keydown', ev => { if (ev.key === 'Enter') searchHf(); });

let cachedCatalogModels = [];

function updateProfPickSummary() {
  let cnt = 0, gb = 0;
  document.querySelectorAll('#profPickList input[type="checkbox"]:checked').forEach(cb => {
    cnt++;
    gb += Number(cb.dataset.gb || 0);
  });
  const el = document.getElementById('profPickSummary');
  if (el) el.textContent = `${cnt} · ~${gb.toFixed(1)} GB`;
}

function renderProfPicker() {
  const box = document.getElementById('profPickList');
  if (!box) return;
  box.innerHTML = '';
  const frag = document.createDocumentFragment();
  cachedCatalogModels.forEach(m => {
    const lbl = document.createElement('label');
    lbl.className = 'profile-pick-row';
    const cb = document.createElement('input');
    cb.type = 'checkbox';
)LAIS_HTML",
            R"LAIS_HTML(    cb.value = m.key;
    cb.dataset.gb = String(m.approx_gb || 0);
    cb.dataset.safety = m.safety || 'standard';
    cb.dataset.tiers = Array.isArray(m.tiers) ? m.tiers.join(',') : '';
    cb.onchange = updateProfPickSummary;
    const span = document.createElement('span');
    span.style.flex = '1';
    span.innerHTML = `<strong>${escHtml(m.key)}</strong> <span class="badge">${escHtml(m.category || '')}</span> <span class="badge">${escHtml(m.safety || '')}</span> <span style="color:var(--text-faint);font-size:11px">~${Number(m.approx_gb || 0).toFixed(1)} GB</span>`;
    lbl.appendChild(cb);
    lbl.appendChild(span);
    frag.appendChild(lbl);
  });
  box.appendChild(frag);
  updateProfPickSummary();
}

async function loadDownloadProfiles() {
  try {
    const r = await fetch('/api/models/profiles');
    if (!r.ok) return;
    const d = await r.json();
    const list = document.getElementById('profilesList');
    if (!list) return;
    list.innerHTML = '';
    const profiles = d.profiles || [];
    const frag = document.createDocumentFragment();

    profiles.forEach(pr => {
      const card = document.createElement('div');
      card.className = 'profile-card';
      const displayName = pr.builtin ? (tUi('profiles.builtin_' + pr.id) !== ('profiles.builtin_' + pr.id) ? tUi('profiles.builtin_' + pr.id) : pr.name) : pr.name;
      const badgeCls = pr.builtin ? 'badge' : 'badge ok';
      const badgeTxt = pr.builtin ? tUi('profiles.badge_builtin') : tUi('profiles.badge_user');
      const doneBadge = (pr.installed_count >= pr.total_count && pr.total_count > 0) ? 'ok' : '';

      const head = document.createElement('div');
      head.className = 'profile-card-head';
      head.innerHTML = `<div class="list-item-info">
        <div class="list-item-title">${escHtml(displayName)} <span class="${badgeCls}">${escHtml(badgeTxt)}</span> <span class="badge ${doneBadge}">${pr.installed_count}/${pr.total_count} · ~${Number(pr.approx_gb || 0).toFixed(1)} GB</span></div>
        <div class="list-item-sub">${escHtml(pr.description || '')}</div>
      </div>`;

      const act = document.createElement('div');
      act.className = 'inline-row';

      const dlBtn = document.createElement('button');
      dlBtn.type = 'button';
      dlBtn.className = 'primary';
      dlBtn.textContent = tUi('profiles.download');
      dlBtn.onclick = async () => {
        await fetch('/api/models/install', {
          method: 'POST',
          headers: {'Content-Type': 'application/json'},
          body: JSON.stringify({ keys: pr.keys || [] })
        });
        document.getElementById('profilesModal').classList.remove('open');
        startDlPolling();
      };
      act.appendChild(dlBtn);

      const shareBtn = document.createElement('button');
      shareBtn.type = 'button';
      shareBtn.textContent = tUi('profiles.share');
      shareBtn.onclick = async () => {
        const shareObj = {
          lais_profile_version: 1,
          name: displayName,
          description: pr.description || '',
          keys: pr.keys || []
        };
        const txt = JSON.stringify(shareObj, null, 2);
        try { await navigator.clipboard.writeText(txt); } catch {}
        const blob = new Blob([txt], { type: 'application/json' });
        const a = document.createElement('a');
        a.href = URL.createObjectURL(blob);
        a.download = (pr.id || 'lais_profile') + '.lais-profile.json';
        document.body.appendChild(a);
        a.click();
        setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 400);
        showToast(tUi('profiles.shared_ok'));
      };
      act.appendChild(shareBtn);

      if (!pr.builtin) {
        const delBtn = document.createElement('button');
        delBtn.type = 'button';
        delBtn.className = 'danger';
        delBtn.textContent = '🗑';
        delBtn.onclick = async () => {
          if (!(await showConfirmModal({ title: tUi('confirm.title'), message: tUi('profiles.confirm_delete', { name: displayName }), confirmLabel: tUi('confirm.delete'), danger: true }))) return;
          await fetch('/api/models/profiles/delete', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({ id: pr.id })
          });
          loadDownloadProfiles();
        };
        act.appendChild(delBtn);
      }

      head.appendChild(act);
      const keysDiv = document.createElement('div');
      keysDiv.className = 'profile-keys';
      keysDiv.textContent = (pr.keys || []).join(', ');
      card.appendChild(head);
      card.appendChild(keysDiv);
      frag.appendChild(card);
    });
    list.appendChild(frag);
  } catch {}
}

function switchProfileTab(tabName) {
  document.querySelectorAll('#profilesTabs .tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === tabName));
  document.querySelectorAll('#profilesModal .tab-pane').forEach(p => p.classList.toggle('active', p.id === 'ptab-' + tabName));
  if (tabName === 'list') loadDownloadProfiles();
  if (tabName === 'create') renderProfPicker();
}

document.getElementById('modelsProfilesBtn').onclick = async () => {
  if (!cachedCatalogModels.length) await loadCatalog();
  document.getElementById('profilesModal').classList.add('open');
  switchProfileTab('list');
};
document.getElementById('profilesCloseBtn').onclick = () => document.getElementById('profilesModal').classList.remove('open');
document.getElementById('profilesTabs').onclick = ev => {
  const btn = ev.target.closest('.tab-btn');
  if (btn) switchProfileTab(btn.dataset.tab);
};
document.querySelectorAll('#ptab-create [data-pfilter]').forEach(btn => {
  btn.onclick = () => {
    const f = btn.dataset.pfilter;
    document.querySelectorAll('#profPickList input[type="checkbox"]').forEach(cb => {
      const saf = cb.dataset.safety || '';
      const trs = (cb.dataset.tiers || '').split(',');
      if (f === 'all') cb.checked = true;
      else if (f === 'clear') cb.checked = false;
      else if (f === 'std') cb.checked = (saf === 'standard' || saf === 'universal');
      else if (f === 'unc') cb.checked = (saf === 'uncensored' || saf === 'universal');
      else if (f === 'eco') cb.checked = trs.includes('eco');
      else if (f === 'high') cb.checked = trs.includes('high');
    });
    updateProfPickSummary();
  };
});
document.getElementById('profSaveBtn').onclick = async () => {
  const name = document.getElementById('profNameInput').value.trim();
  const description = document.getElementById('profDescInput').value.trim();
  const keys = Array.from(document.querySelectorAll('#profPickList input[type="checkbox"]:checked')).map(cb => cb.value);
  if (!name || !keys.length) { showToast('Name & models required'); return; }
  const r = await fetch('/api/models/profiles', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({ name, description, keys })
  });
  if (r.ok) {
    document.getElementById('profNameInput').value = '';
    document.getElementById('profDescInput').value = '';
    showToast(tUi('profiles.saved'));
    switchProfileTab('list');
  }
};
document.getElementById('profImportFileBtn').onclick = () => document.getElementById('profImportFile').click();
document.getElementById('profImportFile').onchange = ev => {
  const f = ev.target.files && ev.target.files[0];
  if (!f) return;
  const rd = new FileReader();
  rd.onload = () => { document.getElementById('profImportText').value = String(rd.result || ''); };
  rd.readAsText(f);
};
document.getElementById('profImportBtn').onclick = async () => {
  const rawTxt = document.getElementById('profImportText').value.trim();
  if (!rawTxt) return;
  try { JSON.parse(rawTxt); } catch { showToast('Invalid JSON'); return; }
  const r = await fetch('/api/models/profiles/import', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: rawTxt
  });
  const d = await r.json().catch(() => ({}));
  if (r.ok && d.ok) {
    document.getElementById('profImportText').value = '';
    showToast(tUi('profiles.imported'));
    switchProfileTab('list');
  } else {
    showToast(d.error || 'Import failed');
  }
};

// Init
setTheme(localStorage.getItem('lais_theme') || 'dark');
loadLanguage(currentLang);
loadSettings();
refreshChats();
pollStatus();
setInterval(pollStatus, 3000);
</script>
</body>
</html>
)LAIS_HTML"
        };
        std::size_t total = 0;
        for (auto sv : kChunks) total += sv.size();
        std::string res;
        res.reserve(total);
        for (auto sv : kChunks) res.append(sv.data(), sv.size());
        return res;
    }();
    return kHtml;
}

} // namespace lais
