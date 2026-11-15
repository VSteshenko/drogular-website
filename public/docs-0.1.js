/* Progressive enhancement for native Markdown code blocks. Source code is
   never parsed as HTML: all tokens are inserted via textContent. */
(() => {
    const keyword = /^(?:alignas|alignof|auto|bool|break|case|catch|char|class|concept|const|constexpr|continue|co_await|co_return|decltype|default|delete|do|double|else|enum|explicit|false|float|for|friend|if|inline|int|long|namespace|new|noexcept|nullptr|operator|override|private|protected|public|requires|return|short|signed|sizeof|static|struct|switch|template|this|throw|true|try|typedef|typename|union|unsigned|using|virtual|void|volatile|while)$/;
    const tokenPattern = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|^[ \t]*#[^\n]*|\b[A-Za-z_][A-Za-z_0-9]*\b)/gm;
    for (const code of document.querySelectorAll('.docs-article pre > code')) {
        const text = code.textContent || '';
        const pre = code.parentElement;
        const language = Array.from(code.classList).find(c => c.startsWith('language-')) || '';
        const cpp = ['language-cpp', 'language-c++', 'language-c', 'language-hpp', 'language-cc'].includes(language);
        if (cpp) {
            const fragment = document.createDocumentFragment();
            let last = 0;
            for (const match of text.matchAll(tokenPattern)) {
                const pos = match.index;
                if (pos > last) fragment.appendChild(document.createTextNode(text.slice(last, pos)));
                const token = match[0];
                const cls = token.startsWith('//') || token.startsWith('/*') ? 'docs-code-comment'
                    : token.startsWith('#') ? 'docs-code-preprocessor'
                    : token.startsWith('"') || token.startsWith("'") ? 'docs-code-string'
                    : keyword.test(token) ? 'docs-code-keyword' : '';
                if (cls) {
                    const span = document.createElement('span');
                    span.className = cls;
                    span.textContent = token;
                    fragment.appendChild(span);
                } else fragment.appendChild(document.createTextNode(token));
                last = pos + token.length;
            }
            fragment.appendChild(document.createTextNode(text.slice(last)));
            code.replaceChildren(fragment);
        }
        if (!navigator.clipboard || !window.isSecureContext) continue;
        const button = document.createElement('button');
        button.type = 'button';
        button.className = 'docs-copy';
        const german = document.documentElement.lang === 'de';
        button.textContent = german ? 'Kopieren' : 'Copy';
        button.setAttribute('aria-label', german ? 'Code kopieren' : 'Copy code');
        button.addEventListener('click', async () => {
            try {
                await navigator.clipboard.writeText(text);
                button.textContent = german ? 'Kopiert' : 'Copied';
                button.setAttribute('aria-label', german ? 'Code kopiert' : 'Code copied');
            } catch (_) {
                button.textContent = german ? 'Kopieren' : 'Copy';
            }
        });
        pre.appendChild(button);
    }
})();
