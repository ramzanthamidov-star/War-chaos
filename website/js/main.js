// War Chaos — website behaviour.
// Music player (CC0 orchestral score) + download links + xattr command copy.
(function () {
  // --------------------------------------------------------------------------
  // Configuration — set RELEASES_BASE to your GitHub releases URL once.
  // Example: 'https://github.com/<YOUR_GITHUB_USER>/ww2-dogfight/releases/latest/download'
  // --------------------------------------------------------------------------
  var RELEASES_BASE = "https://github.com/ramzanthamidov-star/War-chaos/releases/latest/download";

  var music = document.getElementById("bg-music");
  var btnMute = document.getElementById("btn-mute");
  var slider = document.getElementById("slider-volume");
  var volumeLabel = document.getElementById("volume-label");
  var btnMac = document.getElementById("btn-mac");
  var btnWin = document.getElementById("btn-win");
  var btnCopy = document.getElementById("btn-copy");
  var copyHint = document.getElementById("copy-hint");

  var isMuted = false;
  var started = false;   // browsers block audio until first user gesture

  // Wire download buttons.
  btnMac.href = RELEASES_BASE + "/Launcher_Mac.zip";
  btnWin.href = RELEASES_BASE + "/Launcher_Win.zip";

  // Direct game downloads for players who skip the launcher.
  var btnMacGame = document.getElementById("btn-mac-game");
  var btnWinGame = document.getElementById("btn-win-game");
  if (btnMacGame) btnMacGame.href = RELEASES_BASE + "/WarChaos-mac.zip";
  if (btnWinGame) btnWinGame.href = RELEASES_BASE + "/WarChaos-windows.zip";

  // Live version readout: proves the site is serving the current release.
  // The timestamp query defeats CDN caching of version.json.
  fetch("version.json?t=" + Date.now())
    .then(function (r) { return r.json(); })
    .then(function (v) {
      var line = document.getElementById("version-line");
      if (line && v.version) line.textContent = "latest release: v" + v.version;
    })
    .catch(function () {
      var line = document.getElementById("version-line");
      if (line) line.textContent = "";
    });

  // Volume slider.
  slider.addEventListener("input", function () {
    var v = parseFloat(slider.value);
    music.volume = v;
    volumeLabel.textContent = Math.round(v * 100) + "%";
    updateMuteIcon();
  });

  // Mute / Unmute toggle.
  btnMute.addEventListener("click", function () {
    ensureStarted();
    isMuted = !isMuted;
    music.muted = isMuted;
    updateMuteIcon();
    btnMute.setAttribute("aria-pressed", String(isMuted));
  });

  function ensureStarted() {
    if (started) return;
    started = true;
    music.play().catch(function () {
      // Autoplay still blocked — user must click once; music is ready to play.
    });
  }

  function updateMuteIcon() {
    var vol = music.volume;
    var muted = music.muted || vol <= 0;
    btnMute.textContent = muted ? "\u{1F507}" : "\u{1F50A}"; // 🔇 / 🔊
    btnMute.classList.toggle("pressed", !muted && vol > 0);
    btnMute.title = muted ? "Unmute music" : "Mute music";
  }

  // Start music on the very first interaction anywhere on the page.
  function bootMusic() {
    ensureStarted();
    if (!isMuted) music.muted = false;
    updateMuteIcon();
    window.removeEventListener("pointerdown", bootMusic);
    window.removeEventListener("keydown", bootMusic);
  }
  window.addEventListener("pointerdown", bootMusic, { once: true });
  window.addEventListener("keydown", bootMusic, { once: true });

  // One-click copy for the macOS quarantine command.
  var CMD = 'xattr -cr "$HOME/Downloads/War Chaos Launcher.app"';
  btnCopy.addEventListener("click", function () {
    var success = false;
    function finishCopy() {
      copyHint.classList.add("show");
      btnCopy.textContent = success ? "Copied!" : "Copy failed";
      spawnSparks(btnCopy);
      setTimeout(function () {
        copyHint.classList.remove("show");
        btnCopy.textContent = "Copy command";
      }, 1600);
    }
    function fallbackCopy() {
      var ta = document.createElement("textarea");
      ta.value = CMD;
      ta.setAttribute("readonly", "");
      ta.style.position = "absolute";
      ta.style.left = "-9999px";
      document.body.appendChild(ta);
      ta.select();
      try { success = document.execCommand("copy"); } catch (e) { success = false; }
      document.body.removeChild(ta);
      finishCopy();
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(CMD).then(function () {
        success = true; finishCopy();
      }).catch(fallbackCopy);
    } else {
      fallbackCopy();
    }
  });

  // Sparkling stars on click
  function spawnSparks(el) {
    var rect = el.getBoundingClientRect();
    var cx = rect.left + rect.width / 2;
    var cy = rect.top + rect.height / 2;
    var count = 14;
    for (var i = 0; i < count; i++) {
      var spark = document.createElement("div");
      spark.className = "sparkle";
      var angle = (i / count) * Math.PI * 2;
      var dist = 24 + Math.random() * 46;
      var tx = Math.cos(angle) * dist;
      var ty = Math.sin(angle) * dist;
      spark.style.left = cx + "px";
      spark.style.top = cy + "px";
      spark.style.setProperty("--tx", tx + "px");
      spark.style.setProperty("--ty", ty + "px");
      document.body.appendChild(spark);
      setTimeout(function (s) { return function() { s.remove(); }; }(spark), 700);
    }
  }
})();
