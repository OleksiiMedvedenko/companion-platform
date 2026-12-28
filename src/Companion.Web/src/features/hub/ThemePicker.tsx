import { useState } from "react";
import type { HubMessages } from "../../localization/hubMessages";
import { loadTheme, saveTheme, themes } from "./theme";

export function ThemePicker({ t }: { t: HubMessages }) {
    const [theme, setTheme] = useState(loadTheme);
    return (
        <section className="panel" aria-labelledby="theme-title">
            <h2 id="theme-title">{t.themeTitle}</h2>
            <div className="theme-grid">
                {themes.map((item) => (
                    <button key={item} className="theme-card" data-theme={item} aria-pressed={theme === item}
                        onClick={() => { saveTheme(item); setTheme(item); }}>
                        <span className="theme-sample" aria-hidden="true"><i /><i /></span>
                        <strong>{t.themes[item]}</strong>
                    </button>
                ))}
            </div>
            <p className="muted small">{t.themeNote}</p>
        </section>
    );
}
