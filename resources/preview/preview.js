/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * TriMark preview page script. It receives the document body, styles and
 * scripts from the C++ side through the signal-only QWebChannel bridge and
 * keeps the scroll position when the body is replaced.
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

  function removeNodes(selector) {
    document.querySelectorAll(selector).forEach(function (node) {
      if (node.parentNode) {
        node.parentNode.removeChild(node);
      }
    });
  }

  function applyStyles(urls) {
    removeNodes("link[data-trimark-style]");
    (urls || []).forEach(function (url, index) {
      var link = document.createElement("link");
      link.rel = "stylesheet";
      link.href = url;
      link.setAttribute("data-trimark-style", String(index));
      document.head.appendChild(link);
    });
  }

  function applyScripts(urls) {
    removeNodes("script[data-trimark-script]");
    (urls || []).forEach(function (url, index) {
      var script = document.createElement("script");
      script.src = url;
      script.setAttribute("data-trimark-script", String(index));
      document.body.appendChild(script);
    });
  }

  window.trimarkApply = function (payload) {
    if (!payload) {
      return;
    }
    if (typeof payload.html === "string") {
      applyContent(payload.html);
    }
    if (Array.isArray(payload.styles)) {
      applyStyles(payload.styles);
    }
    if (Array.isArray(payload.scripts)) {
      applyScripts(payload.scripts);
    }
  };

  function connectBridge() {
    if (typeof QWebChannel === "undefined" || typeof qt === "undefined") {
      return;
    }
    new QWebChannel(qt.webChannelTransport, function (channel) {
      bridge = channel.objects.trimark;
      if (!bridge) {
        return;
      }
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
