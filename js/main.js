// War Chaos — website behaviour.
// Music player (CC0 orchestral score) + download links + xattr command copy.
(function () {
  // --------------------------------------------------------------------------
  // Configuration — set RELEASES_BASE to your GitHub releases URL once.
  // Example: 'https://github.com/<YOUR_GITHUB_USER>/ww2-dogfight/releases/latest/download'
  // --------------------------------------------------------------------------
  var RELEASES_BASE = "https://github.com/ramzanthamidov-star/War-chaos/releases/latest/download";

  // --------------------------------------------------------------------------
  // Interface translation — English, Русский, Español. The choice persists in
  // localStorage and the picker in the header cycles languages. Coverage uses
  // data-i18n keys; anything missing falls back to the English in the markup.
  // --------------------------------------------------------------------------
  var WC_STRINGS = {
    "tagline": {
      ru: "ОТ БИПЛАНОВ ДО ОРБИТАЛЬНЫХ СТАНЦИЙ — Тактические воздушные и танковые сражения, 1937–2042",
      es: "DE BIPLANOS A ESTACIONES ORBITALES — Combate aéreo y blindado táctico, 1937–2042"
    },
    "language-label": { ru: "Язык", es: "Idioma" },
    "intro": {
      ru: "Восемьдесят истребителей за век воздушной войны — от бипланов Gladiator до стелс-концептов 2040-х — и восемьдесят танков вплоть до эры рельсотронов. Сражайтесь в техдеревьях четырёх наций, дуэлируйте над сельской местностью или поднимитесь на 100 км и взломайте орбитальные станции среди звёзд. Мультиплеер по LAN и каждый сам за себя, поструктурные повреждения, выпускаемое шасси, тепловые ловушки против ракет, энергетические щиты, экономика Грозового Металла с пятью линиями улучшений и полные русские и испанские экипажи. Создано на raylib — без установщиков и слежки.",
      es: "Ochenta cazas a lo largo de un siglo de guerra aérea — desde biplanos Gladiator hasta conceptos furtivos de 2040 — y ochenta tanques hasta la era del cañón de riel. Combate en los árboles tecnológicos de cuatro naciones, duelo sobre el campo o asciende a 100 km y rompe estaciones orbitales entre las estrellas. Multijugador LAN y todos contra todos, daño estructural por piezas, tren desplegable, bengalas contra misiles, escudos de energía, economía de Metal Trueno con cinco líneas de mejora y tripulaciones completas en ruso y español. Hecho con raylib — sin instaladores ni rastreo."
    },
    "what-you-fly": { ru: "На чём вы летаете и сражаетесь", es: "Lo que vuelas y combates" },
    "li-aircraft": {
      ru: "<strong>80 самолётов, 1937–2042</strong> — четыре нации, семейства исследований, варианты, модели Blender с национальной символикой",
      es: "<strong>80 aviones, 1937–2042</strong> — cuatro naciones, familias de investigación, variantes, modelos Blender con insignias nacionales"
    },
    "li-tanks": {
      ru: "<strong>80 танков до эры рельсотронов</strong> — анатомия брони с уязвимыми зонами, точный баллистический прицел, стрельба от третьего лица",
      es: "<strong>80 tanques hasta la era del cañón de riel</strong> — anatomía de blindaje con puntos débiles, mira balística real, artillería en tercera persona"
    },
    "li-orbital": {
      ru: "<strong>Орбитальные бои на 100 км</strong> — парящие станции-аэродромы, чёрное небо, земля внизу",
      es: "<strong>Combate orbital a 100 km</strong> — estaciones aeródromo levitantes, cielo negro, la tierra abajo"
    },
    "li-honest": {
      ru: "<strong>Честные системы</strong> — предупреждения о захвате ракет, ловушки, действительно уводящие ГСН, реалистичная физика крушения, полевое восстановление",
      es: "<strong>Sistemas honestos</strong> — avisos de fijación de misiles, bengalas que seducen buscadores, física de choque realista, recuperación en campo"
    },
    "li-lan": {
      ru: "<strong>LAN-мультиплеер и FFA</strong> — каждая машина сама за себя, разбросанные появления, без союзников",
      es: "<strong>Multijugador LAN y FFA</strong> — cada máquina por sí misma, apariciones dispersas, sin aliados"
    },
    "li-langs": {
      ru: "<strong>English, Русский, Español</strong> — полный перевод интерфейса, родные экипажи",
      es: "<strong>English, Русский, Español</strong> — traducción completa de la interfaz, tripulaciones nativas"
    },
    "deploy": { ru: "Развернуть лаунчер", es: "Desplegar el lanzador" },
    "first-run": { ru: "Первый запуск на macOS — снять карантин Gatekeeper", es: "Primer inicio en macOS — quitar la cuarentena de Gatekeeper" },
    "step-download": { ru: "Загрузите <strong>Launcher_Mac.zip</strong> (Safari распакует автоматически)", es: "Descarga <strong>Launcher_Mac.zip</strong> (Safari lo extrae solo)" },
    "step-terminal": { ru: "Откройте <strong>Терминал</strong>", es: "Abre <strong>Terminal</strong>" },
    "step-paste": { ru: "Вставьте и выполните команду ниже", es: "Pega y ejecuta el comando de abajo" },
    "step-play": { ru: "Дважды щёлкните <strong>War Chaos Launcher.app</strong> для игры", es: "Doble clic en <strong>War Chaos Launcher.app</strong> para jugar" },
    "copy-cmd": { ru: "Копировать команду", es: "Copiar comando" },
    "launcher-note": {
      ru: "Лаунчер проверяет обновления при запуске и автоматически загружает подходящий игровой клиент — просто запустите его и нажмите ИГРАТЬ.",
      es: "El lanzador busca actualizaciones al iniciar y descarga el cliente de juego automáticamente — ejecútalo y pulsa JUGAR."
    },
    "audio-note": { ru: "Эпическая оркестровая музыка CC0 — начнётся с первого нажатия", es: "Epica orquestal CC0 — comienza con tu primer clic" }
  };

  var WC_LANGS = ["en", "ru", "es"];
  var WC_LANG_NAMES = { en: "English", ru: "Русский", es: "Español" };
  var wcLang = localStorage.getItem("wc-lang") || "en";
  if (WC_LANGS.indexOf(wcLang) < 0) wcLang = "en";

  function wcApplyLang() {
    var elems = document.querySelectorAll("[data-i18n]");
    elems.forEach(function (el) {
      var key = el.getAttribute("data-i18n");
      if (!el.hasAttribute("data-i18n-en")) el.setAttribute("data-i18n-en", el.innerHTML);
      var entry = WC_STRINGS[key];
      if (wcLang === "en" || !entry || !entry[wcLang]) el.innerHTML = el.getAttribute("data-i18n-en");
      else el.innerHTML = entry[wcLang];
    });
    var name = document.getElementById("lang-name");
    if (name) name.textContent = WC_LANG_NAMES[wcLang];
    document.documentElement.lang = wcLang;
    // Translated text fragments outside data-i18n coverage.
    var btnMac = document.getElementById("btn-mac");
    var btnWin = document.getElementById("btn-win");
    var btnMacGame = document.getElementById("btn-mac-game");
    var btnWinGame = document.getElementById("btn-win-game");
    var dl = {
      en: ["Download Launcher for macOS", "Download Launcher for Windows", "Direct game download (macOS)", "Direct game download (Windows)"],
      ru: ["Скачать лаунчер для macOS", "Скачать лаунчер для Windows", "Игра напрямую (macOS)", "Игра напрямую (Windows)"],
      es: ["Descargar lanzador para macOS", "Descargar lanzador para Windows", "Descarga directa del juego (macOS)", "Descarga directa del juego (Windows)"]
    }[wcLang];
    if (btnMac) btnMac.innerHTML = '<span class="btn-icon">&#127969;</span> ' + dl[0];
    if (btnWin) btnWin.innerHTML = '<span class="btn-icon">&#127959;</span> ' + dl[1];
    if (btnMacGame) btnMacGame.innerHTML = '<span class="btn-icon">&#9992;</span> ' + dl[2];
    if (btnWinGame) btnWinGame.innerHTML = '<span class="btn-icon">&#9992;</span> ' + dl[3];
  }

  var picker = document.getElementById("lang-picker");
  if (picker) {
    picker.addEventListener("click", function () {
      wcLang = WC_LANGS[(WC_LANGS.indexOf(wcLang) + 1) % WC_LANGS.length];
      localStorage.setItem("wc-lang", wcLang);
      wcApplyLang();
    });
  }
  wcApplyLang();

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
      if (line && v.version) {
        var vt = { en: "latest release: v", ru: "последний релиз: v", es: "última versión: v" }[wcLang];
        line.textContent = vt + v.version;
      }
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
