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
  var CMD = 'xattr -cr "~/Downloads/War Chaos Launcher.app"';
  btnCopy.addEventListener("click", function () {
    navigator.clipboard.writeText(CMD).then(function () {
      copyHint.classList.add("show");
      btnCopy.textContent = "Copied!";
      setTimeout(function () {
        copyHint.classList.remove("show");
        btnCopy.textContent = "Copy command";
      }, 1600);
    });
  });
})();
