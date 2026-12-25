/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * TriMark preview page script. It reads the document body, styles, scripts,
 * font size, front matter visibility, text width, custom colours and scroll target once
 * from the read-only QWebChannel bridge ("trimark"), then follows their notify
 * signals and keeps the scroll position when the body is replaced or the font
 * size changes.
 */
(function () {
  "use strict";

  var bridge = null;

  var defaultFontSize = 15;
  // Sequence of the scroll target this page has already handled. The target is
  // read on connect and only its sequence is recorded, so loading the page or
  // re-creating the bridge never scrolls on its own.
  var lastScrollSeq = 0;
  // Number of the latest scroll request. A restore that waits for the next
  // frame runs only if nothing scrolled the page on purpose in the meantime.
  var scrollRequest = 0;
  // State the page already shows. Re-publishing the same state (a re-created
  // bridge sends it again) must not touch the DOM: replacing the body or the
  // stylesheets would drop the scroll position.
  var lastHtml = null;
  var lastFontSize = null;
  var lastFrontmatter = null;
  var lastFullWidth = false;
  var fontSizeProperty = "--trimark-font-size";
  var hideFrontmatterClass = "trimark-hide-frontmatter";
  var fullWidthClass = "trimark-full-width";
  var customColoursClass = "trimark-custom-colours";
  var colourProperties = {
    background: "--trimark-c-background",
    text: "--trimark-c-text",
    link: "--trimark-c-link",
    codeBackground: "--trimark-c-code-bg",
    codeText: "--trimark-c-code-text",
    border: "--trimark-c-border",
    muted: "--trimark-c-muted"
  };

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
    scrollRequest += 1;
    var request = scrollRequest;
    restore();
    window.requestAnimationFrame(function () {
      if (request === scrollRequest) {
        restore();
      }
    });
  }

  function applyContent(html) {
    var element = article();
    if (!element) {
      return;
    }
    var markup = typeof html === "string" ? html : "";
    if (markup === lastHtml) {
      return;
    }
    lastHtml = markup;
    var ratio = scrollRatio();
    element.innerHTML = markup;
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
    if (size === lastFontSize) {
      return;
    }
    lastFontSize = size;
    var ratio = scrollRatio();
    element.style.setProperty(fontSizeProperty, size + "px");
    restoreScrollRatio(ratio);
  }

  // The scroll position is deliberately left to the browser's scroll anchoring
  // (overflow-anchor: auto, the default), which keeps the content the user is
  // reading in place when the block appears or disappears. Restoring a scroll
  // ratio here would move that content by the height difference and override
  // the anchoring.
  function applyFrontmatter(show) {
    var element = article();
    if (!element) {
      return;
    }
    var visible = show !== false;
    if (visible === lastFrontmatter) {
      return;
    }
    lastFrontmatter = visible;
    element.classList.toggle(hideFrontmatterClass, !visible);
  }

  // The new width rewraps the text, so the relative position is restored.
  function applyFullWidth(enabled) {
    var element = article();
    if (!element) {
      return;
    }
    var full = enabled === true;
    if (full === lastFullWidth) {
      return;
    }
    lastFullWidth = full;
    var ratio = scrollRatio();
    element.classList.toggle(fullWidthClass, full);
    restoreScrollRatio(ratio);
  }

  function isValidHexColour(value) {
    return typeof value === "string" && /^#[0-9a-f]{6}$/.test(value);
  }

  function clearCustomColours() {
    var root = document.documentElement;
    Object.keys(colourProperties).forEach(function (key) {
      root.style.removeProperty(colourProperties[key]);
    });
    root.style.removeProperty("--trimark-c-scheme");
    root.classList.remove(customColoursClass);
  }

  // Defence in depth: C++ sends only validated #rrggbb strings, but the page
  // checks every value again. An invalid map is treated as empty, so the theme
  // colours stay in place and no user text ever reaches CSS.
  function applyCustomColours(colours) {
    var root = document.documentElement;
    if (!colours || typeof colours !== "object") {
      clearCustomColours();
      return;
    }
    var values = {};
    var valid = Object.keys(colourProperties).every(function (key) {
      if (!isValidHexColour(colours[key])) {
        return false;
      }
      values[key] = colours[key];
      return true;
    });
    if (!valid || (colours.scheme !== "light" && colours.scheme !== "dark")) {
      clearCustomColours();
      return;
    }
    Object.keys(colourProperties).forEach(function (key) {
      root.style.setProperty(colourProperties[key], values[key]);
    });
    root.style.setProperty("--trimark-c-scheme", colours.scheme);
    root.classList.add(customColoursClass);
  }

  // The id comes from C++ and is looked up with getElementById only, never as
  // a selector. A link written for GitHub (`[x](#Setup)`) may differ in case,
  // so the lower-cased id is the fallback. An unknown anchor does nothing.
  function scrollToAnchor(id) {
    if (typeof id !== "string" || id.length === 0) {
      return;
    }
    var element = document.getElementById(id);
    if (!element) {
      element = document.getElementById(id.toLowerCase());
    }
    if (element) {
      scrollRequest += 1;
      element.scrollIntoView({ block: "start" });
    }
  }

  // The bridge publishes {seq, anchor}. Only a sequence this page has not seen
  // scrolls: a repeated click on the same heading gets a new sequence and
  // scrolls again, while the same state after a re-created bridge does not.
  function applyScrollTarget(target) {
    if (!target || typeof target.seq !== "number") {
      return;
    }
    if (target.seq === lastScrollSeq) {
      return;
    }
    lastScrollSeq = target.seq;
    scrollToAnchor(target.anchor);
  }

  function applyStyles(urls) {
    var wanted = urls || [];
    var current = [];
    document.querySelectorAll("link[data-trimark-style]").forEach(function (node) {
      current.push(node.getAttribute("href") || "");
    });
    if (current.length === wanted.length
        && current.every(function (url, index) { return url === wanted[index]; })) {
      return;
    }
    document.querySelectorAll("link[data-trimark-style]").forEach(function (node) {
      if (node.parentNode) {
        node.parentNode.removeChild(node);
      }
    });
    wanted.forEach(function (url, index) {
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
      applyFullWidth(bridge.fullWidth);
      applyCustomColours(bridge.colours);
      lastScrollSeq =
        bridge.scrollTarget && typeof bridge.scrollTarget.seq === "number"
          ? bridge.scrollTarget.seq
          : 0;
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
      bridge.fullWidthChanged.connect(function (enabled) {
        applyFullWidth(enabled);
      });
      bridge.coloursChanged.connect(function (colours) {
        applyCustomColours(colours);
      });
      bridge.scrollTargetChanged.connect(applyScrollTarget);
    });
  }

  connectBridge();
})();
