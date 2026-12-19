import { useEffect, useState } from "react";
import { traits } from "../../contracts/dialog";
import type { PersonalityResponse } from "../../contracts/dialog";
import type { DialogMessages } from "../../localization/dialogMessages";
import { getPersonality } from "../../services/dialogApi";

export function PersonalityPanel({ t, online }: { t: DialogMessages; online: boolean }) {
    const [profile, setProfile] = useState<PersonalityResponse | null>(null);
    const [refresh, setRefresh] = useState(0);
    useEffect(() => {
        if (!online) return;
        const controller = new AbortController();
        const signal = AbortSignal.any([controller.signal, AbortSignal.timeout(3000)]);
        void getPersonality(signal).then((value) => {
            if (!signal.aborted) setProfile(value);
        }).catch(() => {
            if (!controller.signal.aborted) setProfile(null);
        });
        return () => controller.abort();
    }, [online, refresh]);
    const visible = online ? profile : null;
    return (
        <section className="dialog-profile" aria-labelledby="profile-title">
            <h2 id="profile-title">{t.profile}</h2>
            <p className="muted small">{t.profileHint}</p>
            {visible ? (
                <>
                    <p className="small">{t.provider}: <code>{visible.provider}</code></p>
                    <p className="small">{t.defaultLocale}: <code>{visible.profile.defaultLocale}</code></p>
                    <div className="trait-list">
                        {traits.map((trait) => (
                            <div key={trait}>
                                <label htmlFor={`trait-${trait}`}>
                                    {trait === "humor" ? t.humorTrait : t[trait]}
                                    <strong>{visible.profile[trait]}/100</strong>
                                </label>
                                <meter id={`trait-${trait}`} min={0} max={100} value={visible.profile[trait]} />
                            </div>
                        ))}
                    </div>
                </>
            ) : <p className="muted small">{t.profileMissing}</p>}
            <button disabled={!online} onClick={() => setRefresh((value) => value + 1)}>{t.refresh}</button>
        </section>
    );
}
