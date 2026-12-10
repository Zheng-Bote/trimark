/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * TriMark preview page script. It reads the document body, styles and scripts
 * once from the read-only QWebChannel bridge ("trimark"), then follows their
 * notify signals and keeps the scroll position when the body is replaced.
 */
(function () {
  "use strict";

  var bridge = null;

  function article() {
    return document.getElementById("content");
  }

  function applyContent(html) {
    var element = article();
    if (!element) {
      return;
    }

    var root = document.documentElement;
    var beforeHeight = Math.max(root.scrollHeight, 0);
    var beforeTop = window.scrollY || root.scrollTop || 0;
    var ratio = beforeHeight > 0 ? Math.min(Math.max(beforeTop / beforeHeight, 0), 1) : 0;

    element.innerHTML = typeof html === "string" ? html : "";

    window.requestAnimationFrame(function () {
      var afterHeight = Math.max(root.scrollHeight, 0);
      window.scrollTo(0, Math.round(ratio * afterHeight));
    });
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
      bridge.contentChanged.connect(function (html) {
        applyContent(html);
      });
      bridge.stylesChanged.connect(function (urls) {
        applyStyles(urls);
      });
      bridge.scriptsChanged.connect(function (urls) {
        applyScripts(urls);
      });
    });
  }

  connectBridge();
})();
