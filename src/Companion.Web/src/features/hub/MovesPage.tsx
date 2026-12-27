import type { HubMessages } from "../../localization/hubMessages";
import type { Locale } from "../../localization/messages";
import { TestCardView } from "../tests/TestCardView";
import type { TestId, TestsSnapshot } from "../tests/robotTests";

type Props = { t: HubMessages; locale: Locale; tests: TestsSnapshot; run: (id: TestId) => void };

export function MovesPage({ t, locale, tests, run }: Props) {
    return (
        <section className="panel robot-tests">
            <p className="muted">{t.movesHint}</p>
            <div className="test-grid">
                {(["alive", "photo"] as const).map((id) => <TestCardView key={id} id={id} snapshot={tests} locale={locale} run={run} />)}
            </div>
            <div className="test-later">
                <h2>{t.laterTitle}</h2>
                <ul>{t.later.map((item) => <li key={item}>{item}</li>)}</ul>
            </div>
        </section>
    );
}
