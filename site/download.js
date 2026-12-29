(function () {
  var REPO = "KookaStudio/KookaPictura";
  var API = "https://api.github.com/repos/" + REPO + "/releases/latest";

  var LINUX = [
    ["rpm", /\.x86_64\.rpm$/i],
    ["rpm (ARM64)", /\.aarch64\.rpm$/i],
    ["deb", /_amd64\.deb$/i],
    ["deb (ARM64)", /_arm64\.deb$/i],
    ["AppImage", /-x86_64\.AppImage$/i],
    ["AppImage (ARM64)", /-aarch64\.AppImage$/i],
    ["snap", /\.snap$/i],
    ["flatpak", /\.flatpak$/i]
  ];

  function find(assets, re) {
    for (var i = 0; i < assets.length; i++) {
      if (re.test(assets[i].name)) return assets[i];
    }
    return null;
  }

  function item(label, a) {
    return a ? { label: label, name: a.name, url: a.browser_download_url } : null;
  }

  function pickAssets(assets) {
    assets = assets || [];
    var linux = [];
    LINUX.forEach(function (f) {
      var a = find(assets, f[1]);
      if (!a) return;
      var it = item(f[0], a);
      if (f[0] === "snap") it.command = "sudo snap install --dangerous ./" + a.name;
      linux.push(it);
    });
    return {
      linux: linux,
      macos: item("dmg", find(assets, /-macOS\.dmg$/i)),
      macosIntel: item("dmg", find(assets, /-macOS-x86_64\.dmg$/i)),
      windows: item("exe", find(assets, /-setup\.exe$/i)),
      windowsPortable: item("zip", find(assets, /-portable\.zip$/i))
    };
  }

  function releaseDate(iso) {
    var d = new Date(iso);
    if (isNaN(d)) return "";
    return d.toLocaleDateString("en-US", { year: "numeric", month: "long", day: "numeric", timeZone: "UTC" });
  }

  if (typeof module !== "undefined" && module.exports) {
    module.exports = { pickAssets: pickAssets, releaseDate: releaseDate };
  }
  if (typeof document === "undefined") return;

  function el(tag, cls, text) {
    var n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text) n.textContent = text;
    return n;
  }

  // Points a static fallback button at the asset and names the file under it.
  function aim(link, it) {
    if (!link || !it) return;
    link.href = it.url;
    link.setAttribute("download", it.name);
    var file = el("span", "dl-file", it.name);
    link.insertAdjacentElement("afterend", file);
  }

  function linuxList(items) {
    var ul = el("ul", "dl-list");
    items.forEach(function (it) {
      var li = el("li");
      var a = el("a", null, it.label);
      a.href = it.url;
      a.setAttribute("download", it.name);
      li.appendChild(a);
      li.appendChild(el("span", "dl-name", it.name));
      if (it.command) li.appendChild(el("code", "dl-command", it.command));
      ul.appendChild(li);
    });
    return ul;
  }

  function apply(release) {
    var picked = pickAssets(release.assets);
    var card = function (os) { return document.querySelector('[data-os-card="' + os + '"]'); };

    var linux = card("linux");
    if (linux && picked.linux.length) {
      var primary = picked.linux.filter(function (i) { return i.label === "AppImage"; })[0] || picked.linux[0];
      var btn = linux.querySelector("[data-primary]");
      btn.textContent = "Download " + primary.label;
      aim(btn, primary);
      var more = linux.querySelector("[data-more]");
      var old = more.querySelector(".dl-list");
      if (old) old.replaceWith(linuxList(picked.linux));
    }
    var mac = card("macos");
    if (mac) {
      aim(mac.querySelector("[data-primary]"), picked.macos);
      // Hidden until a release actually carries the Intel DMG.
      var intel = mac.querySelector("[data-secondary]");
      intel.hidden = !picked.macosIntel;
      aim(intel, picked.macosIntel);
    }
    var win = card("windows");
    if (win) {
      aim(win.querySelector("[data-primary]"), picked.windows);
      aim(win.querySelector("[data-secondary]"), picked.windowsPortable);
    }

    if (release.tag_name) {
      document.querySelectorAll("[data-release-tag]").forEach(function (n) { n.textContent = release.tag_name; });
    }
    var date = releaseDate(release.published_at);
    if (date) {
      document.querySelectorAll("[data-release-date]").forEach(function (n) { n.textContent = " (" + date + ")"; });
    }
  }

  function loadRelease() {
    try {
      var cached = sessionStorage.getItem("kp-release");
      if (cached) return Promise.resolve(JSON.parse(cached));
    } catch (e) {}
    return fetch(API, { headers: { Accept: "application/vnd.github+json" } })
      .then(function (r) {
        if (!r.ok) throw new Error("release lookup " + r.status);
        return r.json();
      })
      .then(function (rel) {
        try { sessionStorage.setItem("kp-release", JSON.stringify(rel)); } catch (e) {}
        return rel;
      });
  }

  // Without the lookup the buttons keep pointing at the latest release page.
  if (document.querySelector("[data-os-card]")) {
    loadRelease().then(apply, function () {});
  }
})();
