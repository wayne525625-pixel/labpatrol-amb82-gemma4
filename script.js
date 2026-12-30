document.addEventListener("DOMContentLoaded", () => {
  // Mobile navbar toggle
  const navToggle = document.getElementById("navToggle");
  const navLinks = document.getElementById("navLinks");
  if (navToggle && navLinks) {
    navToggle.addEventListener("click", () => {
      navLinks.classList.toggle("open");
    });
    navLinks.querySelectorAll("a").forEach((a) => {
      a.addEventListener("click", () => navLinks.classList.remove("open"));
    });
  }

  // Active nav highlight on scroll
  const sections = document.querySelectorAll("section[id], header[id]");
  const navAnchors = document.querySelectorAll(".nav-links a");
  const onScroll = () => {
    let current = "";
    sections.forEach((sec) => {
      const top = sec.offsetTop - 115;
      if (window.scrollY >= top) {
        current = sec.getAttribute("id");
      }
    });
    navAnchors.forEach((a) => {
      a.classList.toggle("active", a.getAttribute("href") === `#${current}`);
    });
  };
  window.addEventListener("scroll", onScroll, { passive: true });
  onScroll();

  // Interactive Tabs (Section 5)
  document.querySelectorAll("[data-tab-group]").forEach((group) => {
    const buttons = group.querySelectorAll(".tab-btn");
    const groupName = group.getAttribute("data-tab-group");
    const panels = document.querySelectorAll(`[data-tab-panel="${groupName}"]`);
    buttons.forEach((btn) => {
      btn.addEventListener("click", () => {
        const target = btn.getAttribute("data-target");
        buttons.forEach((b) => b.classList.toggle("active", b === btn));
        panels.forEach((p) => p.classList.toggle("active", p.id === target));
      });
    });
  });

  // Video Chapter Jump & Synchronized AI Voice Narration (Section 8)
  const demoVideo = document.getElementById("aiDemoVideo");
  document.querySelectorAll(".chapter-chip").forEach((chip) => {
    chip.addEventListener("click", () => {
      if (!demoVideo) return;
      const t = parseFloat(chip.getAttribute("data-time") || "0");
      demoVideo.currentTime = t;
      demoVideo.play();
    });
  });

  const narrateBtn = document.getElementById("narrateBtn");
  if (narrateBtn && demoVideo) {
    const cues = [
      { t: 0.2, said: false, text: "LabPatrol 智慧實驗室巡檢機器人啟動，AMB82-MINI 已連上手機端 Gemma 4 E2B 多模態代理。" },
      { t: 4.5, said: false, text: "使用者下達三號實驗桌巡檢指令，車載喇叭於 115 毫秒內播放音效先行確認，並呼叫語意巡檢工具。" },
      { t: 9.7, said: false, text: "行進途中紅外線測距偵測到前方 15 公分桌面遺留零件盒，本地硬體安全層立即減速繞行。" },
      { t: 15.0, said: false, text: "抵達三號桌定點停穩並降曝光取像，Gemma 4 E2B 辨識出直流電源供應器 13 伏特與示波器尚未關閉。" },
      { t: 21.2, said: false, text: "注意！三號實驗桌電源供應器與示波器未關閉，已亮起警示燈並將現場照片寫入巡檢日誌。" }
    ];
    let narrationEnabled = false;

    const resetCues = (curTime) => {
      cues.forEach((c) => {
        c.said = c.t < curTime - 0.3;
      });
    };

    narrateBtn.addEventListener("click", () => {
      if (!("speechSynthesis" in window)) {
        alert("您的瀏覽器目前不支援 Web Speech 語音合成功能，可直接觀看影片內嵌動態字幕。");
        return;
      }
      narrationEnabled = !narrationEnabled;
      window.speechSynthesis.cancel();
      if (narrationEnabled) {
        narrateBtn.classList.add("playing");
        narrateBtn.textContent = "🔊 AI 語音導覽同步中（點擊關閉）";
        demoVideo.currentTime = 0;
        resetCues(0);
        demoVideo.play();
      } else {
        narrateBtn.classList.remove("playing");
        narrateBtn.textContent = "🔊 搭配 AI 語音旁白播放";
      }
    });

    demoVideo.addEventListener("seeked", () => {
      if (narrationEnabled && "speechSynthesis" in window) {
        window.speechSynthesis.cancel();
        resetCues(demoVideo.currentTime);
      }
    });

    demoVideo.addEventListener("timeupdate", () => {
      if (!narrationEnabled || !("speechSynthesis" in window)) return;
      const ct = demoVideo.currentTime;
      cues.forEach((c) => {
        if (!c.said && ct >= c.t && ct < c.t + 1.5) {
          c.said = true;
          window.speechSynthesis.cancel();
          const u = new SpeechSynthesisUtterance(c.text);
          u.lang = "zh-TW";
          u.rate = 1.12;
          window.speechSynthesis.speak(u);
        }
      });
    });

    demoVideo.addEventListener("ended", () => {
      if (narrationEnabled) {
        narrationEnabled = false;
        narrateBtn.classList.remove("playing");
        narrateBtn.textContent = "🔊 搭配 AI 語音旁白播放";
      }
    });
  }

  // Interactive Gemma 4 Skill Bridge Console Simulator (Section 8)
  const simConsole = document.getElementById("simConsole");
  const simScenarios = {
    patrol3: `[User -> Android App] "檢查 3 號桌電源供應器與示波器是否忘記關機"
[AMB82 Sound-First] 115 ms -> GET /play/ack_chime (200 OK)
[Gemma 4 E2B Plan] Tool Call -> run_js({"action":"patrol","desk":"desk_3"})
[JS Skill Bridge] Whitelist PASSED -> GET http://192.168.1.82:8080/patrol/desk3
[AMB82 Firmware] Stop-to-Capture (-1.0 EV) -> {"ok":true,"ir_cm":42.5,"tilt_deg":0.1,"image":"desk3_snap.jpg"}
[Gemma 4 E2B VLM] 判讀結果：DC 電源供應器紅字 13.00V / 綠字 0.42A 未關；示波器黃色正弦波未關！
[Action & Log] GET /led/alert + TTS 語音告警 + 寫入 TaskLog #LP-DESK3 ✅`,

    obstacle: `[Gemma 4 E2B] Tool Call -> run_js({"action":"patrol","desk":"desk_2"})
[AMB82 Motion] DRV8833 Bounded PWM active (Lease = 800 ms)...
[Local Safety Layer @ 20ms Loop] ⚠ IR Rangefinder = 15.2 cm (< 18.0 cm threshold!)
[Hardware Interlock] 24 ms 內強制切斷 DRV8833 (PWM = 0) + 播放本地 alert_stop.mp3
[WebSocket Push -> Android] {"event":"safety_stop","reason":"ir_obstacle","distance_cm":15.2}
[Gemma 4 E2B Recovery] 已回報使用者：「2 號桌前方 15 公分處偵測到桌面障礙物，已安全煞停待命。」🛡️`,

    tilt: `[AMB82 Local Reflex @ 20ms Loop] ⚠ MPU6050 IMU Pitch = +28.4° (> 25.0° threshold!)
[Hardware Interlock] 19 ms 內緊急關閉雙輪馬達驅動，防止車輪懸空空轉夾傷手指！
[AMB82 RGB & Audio] 切換琥珀色呼吸燈 + 播放本地提示音 /play/pickup_notice
[WebSocket Push -> Android] {"event":"safety_stop","reason":"imu_tilt_pickup","pitch_deg":28.4}
[System Status] 待車身放回水平桌面 (|Pitch/Roll| < 5° 連續 1 秒) 後始解除移動鎖定。🔒`,

    reject: `[Simulated Hallucination] 測試注入越權指令 -> run_js({"action":"raw_pwm","left":999,"gpio":12})
[JS Skill Bridge (index.html)] ⛔ 攔截成功 (耗時 0.8 ms)！
  Error: "Unsupported action: raw_pwm. Allowed vocabulary: status, look, patrol, led, play, stop"
[Defense-in-Depth 測試] 若繞過前端直接呼叫 HTTP GET /gpio/12/high：
[AMB82 DeviceAPI] ⛔ HTTP 404 {"ok":false,"error":"unknown_command"} — 硬體邊界 100% 安全隔離！✅`
  };

  document.querySelectorAll("[data-sim]").forEach((btn) => {
    btn.addEventListener("click", () => {
      if (!simConsole) return;
      const key = btn.getAttribute("data-sim");
      simConsole.textContent = simScenarios[key] || "";
    });
  });

  // Image Lightbox
  const lightbox = document.getElementById("lightbox");
  const lightboxImg = document.getElementById("lightboxImg");
  const lightboxCaption = document.getElementById("lightboxCaption");
  const lightboxClose = document.getElementById("lightboxClose");

  document.querySelectorAll(".zoomable").forEach((img) => {
    img.addEventListener("click", () => {
      lightboxImg.src = img.src;
      lightboxImg.alt = img.alt;
      const fig = img.closest(".figure-box, .hero-visual-card");
      const cap = fig ? fig.querySelector(".figcaption, .hero-visual-cap") : null;
      lightboxCaption.textContent = cap ? cap.textContent : img.alt;
      lightbox.classList.add("open");
    });
  });

  const closeLightbox = () => {
    lightbox.classList.remove("open");
    lightboxImg.src = "";
  };
  if (lightboxClose) lightboxClose.addEventListener("click", closeLightbox);
  if (lightbox) {
    lightbox.addEventListener("click", (e) => {
      if (e.target === lightbox) closeLightbox();
    });
  }
  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape" && lightbox && lightbox.classList.contains("open")) {
      closeLightbox();
    }
  });
});
