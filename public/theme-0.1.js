/* Stage B: small, dependency-free enhancement; CSS handles system theme without JS. */
(function () {
    'use strict';
    var key = 'drogular.website.theme';
    var root = document.documentElement;
    var stored = null;
    try { stored = window.localStorage.getItem(key); } catch (_) { /* storage disabled */ }
    if (stored === 'light' || stored === 'dark') {
        root.setAttribute('data-theme', stored);
    }

    function isDark() {
        var selected = root.getAttribute('data-theme');
        return selected === 'dark' || (selected !== 'light' &&
            window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches);
    }

    function update(toggle) {
        var next = isDark() ? 'light' : 'dark';
        var label = next === 'dark' ? toggle.getAttribute('data-label-dark') : toggle.getAttribute('data-label-light');
        toggle.setAttribute('aria-label', label);
        toggle.setAttribute('title', label);
        toggle.setAttribute('aria-pressed', String(isDark()));
        var text = toggle.querySelector('[data-theme-label]');
        if (text) { text.textContent = next === 'dark' ? toggle.getAttribute('data-mode-dark') : toggle.getAttribute('data-mode-light'); }
    }

    document.addEventListener('DOMContentLoaded', function () {
        var toggle = document.querySelector('[data-theme-toggle]');
        if (!toggle) { return; }
        toggle.hidden = false;
        update(toggle);
        toggle.addEventListener('click', function () {
            var next = isDark() ? 'light' : 'dark';
            root.setAttribute('data-theme', next);
            try { window.localStorage.setItem(key, next); } catch (_) { /* storage disabled */ }
            update(toggle);
        });
        if (window.matchMedia) {
            var scheme = window.matchMedia('(prefers-color-scheme: dark)');
            if (scheme.addEventListener) {
                scheme.addEventListener('change', function () {
                    if (!root.hasAttribute('data-theme')) { update(toggle); }
                });
            }
        }
    });
}());
