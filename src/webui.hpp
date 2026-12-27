#pragma once
// ==============================================================================
// LAIS (Local AI Studio) v3.9.0 - Embedded Local Web UI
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
  border-bottom: 1px solid var(--border); font-size: 11px; color: var(--text-faint);
}
.code-block pre {
  margin: 0; padding: 11px 13px; overflow-x: auto;
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: 12.5px; line-height: 1.55; color: var(--text);
}
.msg-media { margin-top: 10px; display: flex; flex-direction: column; gap: 8px; }
.msg-media img, .msg-media video { max-width: 100%; max-height: 460px; border-radius: 10px; border: 1px solid var(--border); }
.msg-media audio { width: 100%; }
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
  display: flex;)LAIS_HTML",
            R"LAIS_HTML( flex-direction: column; gap: 8px;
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
</style>
</head>
<body>
<div class="app">
  <header class="topbar">
    <div class="brand">
      <span class="brand-dot" id="statusDot"></span>
      <span>LAIS</span>
      <span class="brand-ver">v3.9</span>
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
                <option value="coder" data-i18n="task.coder">코딩·Python</option>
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
              <span data-i18n="python.label">Python 실행</span>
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
            <span class="field-hint" id="modeIndicator"></span>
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
    </div>
    <div class="modal-body">
      <!-- General Tab -->
      <div class="tab-pane active" id="tab-general">
        <div class="field-row">
          <label data-i18n="language.label">인터페이스 언어</label>
          <select id="languageSelect" class="ui-language-select">
            <option value="ko-kr">한국어 (Korean)</option>
            <option value="en-u)LAIS_HTML",
            R"LAIS_HTML(s">English (US)</option>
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
          <label class="toggle-pill" style="width:fit-content">
            <input type="checkbox" id="uncensoredToggle">
            <span id="uncensoredLabel" data-i18n="mode.standard">🛡️ 일반</span>
          </label>
        </div>
        <div class="card-box">
          <label class="toggle-pill" style="border:none;background:transparent;padding:0">
            <input type="checkbox" id="vramOffloadToggle" checked>
            <span style="font-weight:600" data-i18n="settings.vram_offload">VRAM 부족 시 임시파일 청크 오프로드</span>
          </label>
          <div class="field-hint" data-i18n="settings.vram_offload_desc">VRAM이 부족할 때 레이어·KV 캐시·영상 청크를 LAIS 임시 폴더로 분산 처리합니다.</div>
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
          <label data-i18n="settings.path_outputs">생성 결과물 폴더</label>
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
            <button id="modelsInstallAllBtn" data-i18n="models.install_all">⬇ 전체 설치</button>
          </div>
        </div>
        <div id="catalogList" style="display:flex;flex-direction:column;gap:8px"></div>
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
        <div id="hfFilesBox" class="card-box hidden">
          <div style="display:flex;justify-content:space-between;align-items:center">
            <strong id="hfSelectedRepo">-</strong>
            <button class="ghost" id="hfFilesCloseBtn">✕</button>
          </div>
          <div id="hfFilesList" style="display:flex;flex-direction:column;gap:6px"></div>
        </div>
      </div>
    </div>
  </div>
</div>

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
    return origFetch ? origFetch(input, init) : Promi)LAIS_HTML",
            R"LAIS_HTML(se.reject(new Error('Unsupported fetch'));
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
  updateModeIndicator();
  if (!currentMessages.length) renderMessages();
}

function setTheme(theme) {
  const t = theme === 'light' ? 'light' : 'dark';
  document.documentElement.setAttribute('data-theme', t);
  localStorage.setItem('lais_theme', t);
  document.getElementById('themeDarkBtn').classList.toggle('primary', t === 'dark');
  document.getElementById('themeLightBtn').classList.toggle('primary', t === 'light');
}

function updateModeIndicator() {
  const unc = document.getElementById('uncensoredToggle').checked;
  const lbl = document.getElementById('uncensoredLabel');
  lbl.textContent = tUi(unc ? 'mode.uncensored' : 'mode.standard');
  document.getElementById('modeIndicator').textContent = tUi(unc ? 'mode.uncensored' : 'mode.standard');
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
      if (m.engine) metaBits.push(m.engine);
      if (m.tier) metaBits.push(m.tier);
      if (m.route) metaBits.push(m.route);
      if (metaBits.length) {
        const meta = document.createElement('div');
        meta.className = 'msg-meta';
        meta.innerHTML = metaBits.map(x => `<span>${escHtml(x)}</span>`).join('<span class="meta-sep">·</span>');
        bubble.appendChild(meta);
      }
      // Faint collapsible reasoning / Python execution trace
      if (m.thinking && m.thinking.trim()) {
        const det = document.createElement('details');
        det.className = 'think-box';
        det.innerHTML = `<summary>${escHtml(tUi('thinking.show'))}</summary><div class="think-content">${escHtml(m.thinking)}</div>`;
        bubble.appendChild(det);
      }
      const body = document.createElement('div');
      body.className = 'msg-body';
      body.innerHTML = renderMarkdown(m.content || '');
      bubble.appendChild(body);

      if (m.media_url) {
        const media = document.createElement('div');
        media.className = 'msg-media';
        const fname = m.media_url.split('/').pop() || 'output';
        if (m.media_type === 'image') media.innerHTML = `<img src="${escHtml(m.media_url)}" alt="">`;
        else if (m.media_type === 'video') media.innerHTML = `<video src="${escHtml(m.media_url)}" controls></video>`;
        else if (m.media_type === 'audio') media.innerHTML = `<audio src="${escHtml(m.media_url)}" controls></audio>`;
        media.innerHTML += `<a href="${escHtml(m.media_url)}" download="${escHtml(fname)}" style="font-size:12px;color:var(--accent)">${escHtml(tUi('download.file', {name: fname}))}</a>`;
        bubble.appendChild(media);
      }
    } else {
      if (m.attachment_name) {
        const chip = document.createElement('div');
        chip.className = 'attach-chip';
        chip.textContent = tUi('attachment.badge', {name: m.attachment_name});
        bubble.appendChild(chip);
      }
      const body = document.createElement('div');
      body.className = 'msg-body';
      body.style.whiteSpace = 'pre-wrap';
      body.textContent = m.content || '';
      bubble.appendChild(body);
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
      branchBtn.textContent = tUi('branch.here');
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

async function refreshChats() {
  try {
    const r = await fetch('/api/chats');
    if (!r.ok) return;
    const data = await r.json();
    const list = document.getElementById('chatList');
    list.innerHTML = '';
    const chats = data.chats || [];
    if (!chats.length) {
      list.innerHTML = `<div class="chats-empty">${escHtml(tUi('chats.empty'))}</div>`;
      return;
    }
    const frag = document.createDocumentFragment();
    chats.forEach(c => {
      const el = document.createElement('div');
      el.className = 'chat-item' + (c.id === currentChatId ? ' active' : '');
      const title = document.createElement('span');
      title.className = 'chat-item-title';
      title.textContent = c.title || c.id;
      title.title = tUi('chats.count', {title: c.title || c.id, count: c.count || 0});
      const del = document.createElement('button');
      del.className = 'chat-item-del';
      del.textContent = '✕';
      del.title = tUi('chats.delete');
      del.onclick = async (ev) => {
        ev.stopPropagation();
        await fetch('/api/chats/' + encodeU)LAIS_HTML",
            R"LAIS_HTML(RIComponent(c.id), { method: 'DELETE' });
        if (currentChatId === c.id) { currentChatId = ''; currentMessages = []; renderMessages(); }
        refreshChats();
      };
      el.onclick = () => openChat(c.id);
      el.appendChild(title);
      el.appendChild(del);
      frag.appendChild(el);
    });
    list.appendChild(frag);
  } catch {}
}

async function openChat(id) {
  try {
    const r = await fetch('/api/chats/' + encodeURIComponent(id));
    if (!r.ok) return;
    const data = await r.json();
    currentChatId = data.id || id;
    currentMessages = data.messages || [];
    renderMessages();
    refreshChats();
  } catch {}
}

async function branchChat(idx, editBefore) {
  if (!currentChatId) return;
  const r = await fetch('/api/chats/branch', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({ chat_id: currentChatId, message_index: editBefore ? Math.max(-1, idx - 1) : idx })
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

function setBusy(busy) {
  isBusy = busy;
  document.getElementById('sendBtn').classList.toggle('hidden', busy);
  document.getElementById('stopBtn').classList.toggle('hidden', !busy);
  document.getElementById('statusText').textContent = tUi(busy ? 'status.routing' : 'status.idle');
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
  if (isBusy) return;
  const input = document.getElementById('promptInput');
  let prompt = input.value.trim();
  if (!prompt && !attachedFile) return;
  if (!prompt && attachedFile) {
    prompt = tUi(attachedFile.isImage ? 'prompt.analyze_image' : 'prompt.analyze_file');
  }
  const task = document.getElementById('taskSelect').value;
  const tier = document.getElementById('tierSelect').value;
  const uncensored = document.getElementById('uncensoredToggle').checked;
  const reasoning = document.getElementById('reasoningToggle').checked;
  const pythonExec = document.getElementById('pythonExecToggle').checked;
  const webSearch = document.getElementById('searchToggle').checked;
  const durationSec = Number(document.getElementById('videoDurationSelect').value || 30);

  const att = attachedFile;
  input.value = '';
  input.style.height = 'auto';
  clearAttachment();

  currentMessages.push({ role: 'user', content: prompt, attachment_name: att ? att.name : '' });
  currentMessages.push({ role: 'assistant', content: tUi('request.pending'), engine: '', thinking: '' });
  renderMessages();
  setBusy(true);

  try {
    let url = '/api/chat';
    currentRequestId = 'req_' + Date.now() + '_' + Math.random().toString(36).slice(2, 8);
    let payload = {
      request_id: currentRequestId,
      prompt, task, tier, uncensored, reasoning,
      python_exec: pythonExec,
      web_search: webSearch,
      chat_id: currentChatId
    };
    if (att) {
      payload.file_name = att.name;
      if (att.isImage) payload.image_base64 = att.data;
      else if (att.isBinary) payload.file_base64 = att.data;
      else payload.file_text = att.data;
    }
    if (task === 'image') {
      url = '/api/generate-image';
      payload = { request_id: currentRequestId, prompt, tier, uncensored, chat_id: currentChatId };
    } else if (task === 'video') {
      url = '/api/generate-video';
      payload = { request_id: currentRequestId, prompt, tier, uncensored, duration_sec: durationSec, chat_id: currentChatId };
      if (att && att.isImage) payload.image_base64 = att.data;
    } else if (task === 'music') {
      url = '/api/generate-music';
      payload = { request_id: currentRequestId, prompt, tier, uncensored, chat_id: currentChatId };
    }

    const r = await fetch(url, {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify(payload)
    });
    const data = await r.json();
    if (data.chat_id) currentChatId = data.chat_id;

    const last = currentMessages[currentMessages.length - 1];
    if (!r.ok || data.error) {
      last.content = tUi('request.failed', { error: data.error || r.status });
      last.engine = 'error';
    } else {
      last.content = data.reply || data.content || (data.media_url ? '' : tUi('request.empty'));
      last.thinking = data.thinking || '';
      last.engine = data.engine || '';
      last.tier = data.tier || '';
      last.route = data.route || '';
      if (data.media_url) {
        last.media_url = data.media_url;
        last.media_type = data.media_type || (task === 'image' ? 'image' : task === 'video' ? 'video' : task === 'music' ? 'audio' : 'file');
      }
    }
    renderMessages();
    refreshChats();
  } catch (e) {
    currentMessages[currentMessages.length - 1].content = tUi('request.failed', { error: e.message || e });
    renderMessages();
  } finally {
    setBusy(false);
  }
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
    document.getElementById('vramLabel').textContent = vramTot > 0 ? `${(vramUsed/1024).toFixed(1)}/${(vramTot/1024).toFixed(0)}G` : 'CPU';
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
    document.getElementById('hfTokenInput').value = s.hf_token || '';
    const pyInput = document.getElementById('pythonPathInput');
    pyInput.value = s.python_executable || '';
    if (s.resolved_python_executable) pyInput.placeholder = s.resolved_python_executable;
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
      btn.c)LAIS_HTML",
            R"LAIS_HTML(lassName = 'danger';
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
          if (!confirm(tUi('models.confirm_delete', { name: m.key || m.filename }))) return;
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
      }
    } catch {}
  };
  poll();
  dlPollTimer = setInterval(poll, 1200);
}

async function searchHf() {
  const q = document.getElementById('hfSearchInput').value.trim();
  const list = document.getElementById('hfResultsList');
  list.innerHTML = '<div class="field-hint">...</div>';
  document.getElementById('hfFilesBox').classList.add('hidden');
  if (q.includes('/') && !q.includes(' ')) {
    openHfRepoFiles(q);
    list.innerHTML = '';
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
      const row = document.createElement('div');
      row.className = 'list-item';
      row.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(item.id)}</div><div class="list-item-sub">${escHtml(item.pipeline_tag || '')} · ⬇ ${item.downloads || 0} · ♥ ${item.likes || 0}</div></div>`;
      const btn = document.createElement('button');
      btn.textContent = tUi('models.hf_files_btn');
      btn.onclick = () => openHfRepoFiles(item.id);
      row.appendChild(btn);
      frag.appendChild(row);
    });
    list.appendChild(frag);
  } catch (e) {
    list.innerHTML = `<div class="field-hint">${escHtml(e.message)}</div>`;
  }
}

async function openHfRepoFiles(repo) {
  const box = document.getElementById('hfFilesBox');
  const list = document.getElementById('hfFilesList');
  document.getElementById('hfSelectedRepo').textContent = repo;
  box.classList.remove('hidden');
  list.innerHTML = '<div class="field-hint">...</div>';
  try {
    const r = await fetch('/api/hf/files?repo=' + encodeURIComponent(repo));
    const d = await r.json();
    const files = d.files || [];
    list.innerHTML = '';
    if (!files.length) {
      list.innerHTML = `<div class="field-hint">${escHtml(d.error || tUi('models.hf_empty'))}</div>`;
      return;
    }
    const frag = document.createDocumentFragment();
    files.forEach(f => {
      const row = document.createElement('div');
      row.className = 'list-item';
      row.innerHTML = `<div class="list-item-info"><div class="list-item-title">${escHtml(f.path)}</div><div class="list-item-sub">${Number(f.size_gb || 0).toFixed(2)} GB</div></div>`;
      const btn = document.createElement('button');
      btn.className = 'primary';
      btn.textContent = tUi('models.download');
      btn.onclick = async () => {
        const subdir = document.getElementById('hfSubdirSelect').value || 'hf';
        const dr = await fetch('/api/hf/download', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ repo, file: f.path, subdir, url: f.url || '', approx_gb: Number(f.size_gb || 0) })
        });
        const dd = await dr.json();
        showToast(dd.ok ? tUi('models.hf_downloading') : (dd.error || 'Error'));
        if (dd.ok) startDlPolling();
      };
      row.appendChild(btn);
      frag.appendChild(row);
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
document.getElementById('newChatBtn').onclick = () => { currentChatId = ''; currentMessages = []; renderMessages(); refreshChats(); };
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
  loadCacheStatus();
};
document.getElementById('settingsCloseBtn').onclick = () => document.getElementById('settingsModal').classList.remove('open');
document.getElementById('settingsTabs').onclick = ev => {
  const btn = ev.target.closest('.tab-btn');
  if (!btn) return;
  document.querySelectorAll('#settingsTabs .tab-btn').forEach(b => b.classList.toggle('active', b === btn));
  document.querySelectorAll('#settingsModal .tab-pane').forEach(p => p.classList.toggle('active', p.id === 'tab-' + btn.dataset.tab));
  if (btn.dataset.tab === 'python') loadPythonStatus();
  if (btn.dataset.tab === 'cache') loadCacheStatus();
};
document.getElementById('languageSelect').onchange = ev => loadLanguage(ev.target.value);
document.getElementById('themeDarkBtn').onclick = () => setTheme('dark');
document.getElementById('themeLightBtn').onclick = () => setTheme('light');
document.getElementById('uncensoredToggle').onchange = updateModeIndicator;

document.getElementById('saveGeneralBtn').onclick = () => )LAIS_HTML",
            R"LAIS_HTML(saveSettingsPayload({
  vram_chunk_offload: document.getElementById('vramOffloadToggle').checked,
  hf_token: document.getElementById('hfTokenInput').value.trim()
});
document.getElementById('savePathsBtn').onclick = () => saveSettingsPayload({
  custom_models_dir: document.getElementById('pathModelsInput').value.trim(),
  custom_chats_dir: document.getElementById('pathChatsInput').value.trim(),
  custom_media_out_dir: document.getElementById('pathOutputsInput').value.trim(),
  custom_cache_dir: document.getElementById('pathCacheInput').value.trim(),
  custom_venvs_dir: document.getElementById('pathVenvsInput').value.trim(),
  custom_workspaces_dir: document.getElementById('pathWorkspacesInput').value.trim()
});
document.getElementById('savePythonPathBtn').onclick = async () => {
  await saveSettingsPayload({ python_executable: document.getElementById('pythonPathInput').value.trim() });
  loadPythonStatus();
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
  if (!confirm(tUi('settings.python_confirm_clean'))) return;
  const r = await fetch('/api/python/clean-venvs', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ chat_id: '', include_workspaces: false }) });
  const d = await r.json();
  showToast(`Cleaned ${d.removed_count || 0} (${fmtMb(d.freed_mb || 0)})`);
  loadPythonStatus();
};
document.getElementById('cleanAllVenvsBtn').onclick = async () => {
  if (!confirm(tUi('settings.python_confirm_clean'))) return;
  const r = await fetch('/api/python/clean-venvs', { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify({ chat_id: '', include_workspaces: true }) });
  const d = await r.json();
  showToast(`Cleaned ${d.removed_count || 0} (${fmtMb(d.freed_mb || 0)})`);
  loadPythonStatus();
};
document.getElementById('clearCacheBtn').onclick = async () => {
  if (!confirm(tUi('settings.cache_confirm'))) return;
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
};
document.getElementById('modelsCloseBtn').onclick = () => document.getElementById('modelsModal').classList.remove('open');
document.getElementById('modelsRefreshBtn').onclick = loadCatalog;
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
};
document.getElementById('hfSearchBtn').onclick = searchHf;
document.getElementById('hfSearchInput').addEventListener('keydown', ev => { if (ev.key === 'Enter') searchHf(); });
document.getElementById('hfFilesCloseBtn').onclick = () => document.getElementById('hfFilesBox').classList.add('hidden');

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
