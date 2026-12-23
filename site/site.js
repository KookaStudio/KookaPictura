(function () {
  var toggle = document.querySelector(".menu-toggle");
  var menu = document.getElementById("mobile-menu");
  if (toggle && menu) {
    toggle.addEventListener("click", function () {
      var open = menu.hidden;
      menu.hidden = !open;
      toggle.setAttribute("aria-expanded", String(open));
    });
    menu.querySelectorAll("a").forEach(function (a) {
      a.addEventListener("click", function () {
        menu.hidden = true;
        toggle.setAttribute("aria-expanded", "false");
      });
    });
  }

  var tabs = document.querySelectorAll("[data-cap-tab]");
  var cards = document.querySelectorAll("[data-cap-category]");
  tabs.forEach(function (tab) {
    tab.addEventListener("click", function () {
      var want = tab.dataset.capTab;
      tabs.forEach(function (t) { t.setAttribute("aria-pressed", String(t === tab)); });
      cards.forEach(function (c) { c.hidden = want !== "all" && c.dataset.capCategory !== want; });
    });
  });


  var gallery = document.querySelector("[data-gallery]");
  var lightbox = document.getElementById("lightbox");
  if (!gallery || !lightbox) return;

  var slides = Array.prototype.slice.call(gallery.querySelectorAll(".slide"));
  var dots = Array.prototype.slice.call(gallery.querySelectorAll(".gallery-dots button"));
  var caption = gallery.querySelector("[data-gallery-caption]");
  var lightboxImg = lightbox.querySelector(".lightbox-img");
  var lightboxCaption = lightbox.querySelector(".lightbox-caption");
  var closeBtn = lightbox.querySelector(".lightbox-close");
  var fullBtn = gallery.querySelector(".gallery-full");
  var current = 0;
  var timer = null;
  var hovered = false;
  var still = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  var DELAY = 6000;

  function show(i) {
    current = (i + slides.length) % slides.length;
    slides.forEach(function (s, n) { s.classList.toggle("is-active", n === current); });
    dots.forEach(function (d, n) {
      if (n === current) d.setAttribute("aria-current", "true");
      else d.removeAttribute("aria-current");
    });
    var slide = slides[current];
    caption.textContent = slide.dataset.caption;
    if (!lightbox.hidden) {
      var img = slide.querySelector("img");
      lightboxImg.src = img.currentSrc || img.src;
      lightboxImg.alt = img.alt;
      lightboxCaption.textContent = slide.dataset.caption;
    }
  }

  function stop() { clearInterval(timer); timer = null; }
  function start() {
    stop();
    if (still || hovered || !lightbox.hidden || document.hidden) return;
    timer = setInterval(function () { show(current + 1); }, DELAY);
  }
  function step(d) { show(current + d); start(); }

  gallery.querySelector(".gallery-prev").addEventListener("click", function () { step(-1); });
  gallery.querySelector(".gallery-next").addEventListener("click", function () { step(1); });
  dots.forEach(function (d, n) { d.addEventListener("click", function () { show(n); start(); }); });
  gallery.addEventListener("mouseenter", function () { hovered = true; stop(); });
  gallery.addEventListener("mouseleave", function () { hovered = false; start(); });
  gallery.addEventListener("focusin", function () { hovered = true; stop(); });
  gallery.addEventListener("focusout", function () { hovered = false; start(); });
  document.addEventListener("visibilitychange", start);

  function open() {
    lightbox.hidden = false;
    document.body.style.overflow = "hidden";
    show(current);
    stop();
    if (lightbox.requestFullscreen) lightbox.requestFullscreen().catch(function () {});
    closeBtn.focus();
  }

  function close() {
    if (lightbox.hidden) return;
    lightbox.hidden = true;
    lightboxImg.removeAttribute("src");
    document.body.style.overflow = "";
    if (document.fullscreenElement && document.exitFullscreen) document.exitFullscreen().catch(function () {});
    fullBtn.focus();
    start();
  }

  fullBtn.addEventListener("click", open);
  slides.forEach(function (s) { s.addEventListener("click", open); });
  closeBtn.addEventListener("click", close);
  lightbox.querySelector(".lightbox-prev").addEventListener("click", function () { show(current - 1); });
  lightbox.querySelector(".lightbox-next").addEventListener("click", function () { show(current + 1); });
  lightbox.addEventListener("click", function (e) { if (e.target === lightbox) close(); });
  // Esc leaves browser full screen first; close the viewer with it.
  document.addEventListener("fullscreenchange", function () { if (!document.fullscreenElement) close(); });
  document.addEventListener("keydown", function (e) {
    if (lightbox.hidden) return;
    if (e.key === "Escape") close();
    else if (e.key === "ArrowLeft") show(current - 1);
    else if (e.key === "ArrowRight") show(current + 1);
  });

  start();
})();
