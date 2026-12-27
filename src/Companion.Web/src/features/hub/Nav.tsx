import type { HubMessages } from "../../localization/hubMessages";
import { pages } from "./pages";
import type { Page } from "./pages";

const icons: Record<Page, string> = {
    home: "M4 11l8-7 8 7v9H4z", chat: "M4 5h16v11H10l-5 4v-4H4z",
    emotions: "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18M9 10v1M15 10v1M8.5 14.5c2 2 5 2 7 0",
    moves: "M12 3v18M3 12h18M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3",
    checks: "M4 12l5 5L20 6", character: "M12 4a4 4 0 1 0 0 8 4 4 0 0 0 0-8M4 21c0-5 4-7 8-7s8 2 8 7",
    settings: "M4 7h10M18 7h2M4 17h2M10 17h10M16 5v4M8 15v4",
};

export function Nav({ t, page, open }: { t: HubMessages; page: Page; open: (page: Page) => void }) {
    return (
        <nav className="hub-nav" aria-label={t.nav}>
            {pages.map((item) => (
                <button key={item} aria-current={page === item ? "page" : undefined} onClick={() => open(item)}>
                    <svg viewBox="0 0 24 24" aria-hidden="true"><path d={icons[item]} /></svg>
                    {t.pages[item]}
                </button>
            ))}
        </nav>
    );
}
