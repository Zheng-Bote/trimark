/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * TriMark preview page script. It reads the document body, styles, scripts,
 * font size and front matter visibility once from the read-only QWebChannel
 * bridge ("trimark"), then follows their notify signals and keeps the scroll
 * position when the body is replaced or the font size changes.
 */
(function () {
  "use strict";

  var bridge = null;

  var defaultFontSize = 15;
  var fontSizeProperty = "--trimark-font-size";
  var hideFrontmatterClass = "trimark-hide-frontmatter";

  function article() {
    return document.getElementById("content");
  }

  /** @brief Scroll position as a ratio of the full document height. */
  function scrollRatio() {
    var root = document.documentElement;
    var height = Math.max(root.scrollHeight, 0);
    var top = window.scrollY || root.scrollTop || 0;
    return height > 0 ? Math.min(Math.max(top / height, 0), 1) : 0;
  }

  function restoreScrollRatio(ratio) {
    // The style or body change already forced a layout, so the new height is
    // known synchronously; restoring right away avoids a one-frame jump. The
    // frame callback then corrects a height that settled only after layout.
    var restore = function () {
      var height = Math.max(document.documentElement.scrollHeight, 0);
      window.scrollTo(0, Math.round(ratio * height));
    };
    restore();
    window.requestAnimationFrame(restore);
  }

  function applyContent(html) {
    var element = article();
    if (!element) {
      return;
    }
    var ratio = scrollRatio();
    element.innerHTML = typeof html === "string" ? html : "";
    restoreScrollRatio(ratio);
  }

  // The font size is a CSS custom property set through the CSSOM, which the
  // Content-Security-Policy allows; it only blocks style attributes in markup.
  function applyFontSize(pixels) {
    var element = article();
    if (!element) {
      return;
    }
    var size = typeof pixels === "number" && isFinite(pixels) ? pixels : defaultFontSize;
    if (size <= 0) {
      size = defaultFontSize;
    }
    var ratio = scrollRatio();
    element.style.setProperty(fontSizeProperty, size + "px");
    restoreScrollRatio(ratio);
  }

  function applyFrontmatter(show) {
    var element = article();
    if (!element) {
      return;
    }
    element.classList.toggle(hideFrontmatterClass, show === false);
  }

  function applyStyles(urls) {
    document.querySelectorAll("link[data-trimark-style]").forEach(function (node) {
      if (node.parentNode) {
        node.parentNode.removeChild(node);
      }
    });
    (urls || []).forEach(function (url, index) {
      var link = document.createElement("link");
      link.rel = "stylesheet";
      link.href = url;
      link.setAttribute("data-trimark-style", String(index));
      document.head.appendChild(link);
    });
  }

  // Scripts initialise once: a URL that is already present is never inserted
  // again, and scripts that are no longer wanted are removed.
  function applyScripts(urls) {
    var wanted = urls || [];
    var present = [];
    document.querySelectorAll("script[data-trimark-script]").forEach(function (node) {
      var src = node.getAttribute("data-src") || "";
      if (wanted.indexOf(src) < 0) {
        if (node.parentNode) {
          node.parentNode.removeChild(node);
        }
      } else {
        present.push(src);
      }
    });
    wanted.forEach(function (url) {
      if (present.indexOf(url) >= 0) {
        return;
      }
      var script = document.createElement("script");
      script.src = url;
      script.setAttribute("data-src", url);
      script.setAttribute("data-trimark-script", "true");
      document.body.appendChild(script);
    });
  }

  function connectBridge() {
    if (typeof QWebChannel === "undefined" || typeof qt === "undefined") {
      return;
    }
    new QWebChannel(qt.webChannelTransport, function (channel) {
      bridge = channel.objects.trimark;
      if (!bridge) {
        return;
      }
      // The channel handshake is asynchronous: read the full state first so
      // nothing sent before the connection is lost.
      applyContent(bridge.html);
      applyStyles(bridge.styles);
      applyScripts(bridge.scripts);
      applyFontSize(bridge.fontSize);
      applyFrontmatter(bridge.showFrontmatter);
      bridge.contentChanged.connect(function (html) {
        applyContent(html);
      });
      bridge.stylesChanged.connect(function (urls) {
        applyStyles(urls);
      });
      bridge.scriptsChanged.connect(function (urls) {
        applyScripts(urls);
      });
      bridge.fontSizeChanged.connect(function (pixels) {
        applyFontSize(pixels);
      });
      bridge.showFrontmatterChanged.connect(function (show) {
        applyFrontmatter(show);
      });
    });
  }

  connectBridge();
})();
