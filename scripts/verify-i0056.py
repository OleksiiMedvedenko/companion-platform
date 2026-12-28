from contextlib import contextmanager
from pathlib import Path
import os
import socket
import subprocess
import time
from urllib.error import HTTPError, URLError
from urllib.request import Request, build_opener, ProxyHandler

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "src/Companion.Web"
HOST = ROOT / "src/Companion.Host"
DLL = HOST / "bin/Release/net10.0/Companion.Host.dll"
VITE = WEB / "node_modules/vite/bin/vite.js"
ARTIFACTS = ROOT / "artifacts/i0056"
HOST_URL = "http://127.0.0.1:5080"
STUDIO_URL = "http://127.0.0.1:4173"
PAGES = ("Companion", "Conversation", "Emotions", "Moves and camera", "Checks", "Character and look", "Settings")
HTTP = build_opener(ProxyHandler({}))


def require(condition, message):
    if not condition:
        raise AssertionError(message)
    print(f"PASS: {message}", flush=True)


def status(url, method="GET", origin=None):
    headers = {"Content-Type": "application/json"} if method == "POST" else {}
    if origin:
        headers["Origin"] = origin
    request = Request(url, data=b"{}" if method == "POST" else None,
                      headers=headers, method=method)
    try:
        with HTTP.open(request, timeout=2) as response:
            return response.status
    except HTTPError as error:
        return error.code


def ensure_free(port):
    with socket.socket() as sock:
        sock.settimeout(0.5)
        if sock.connect_ex(("127.0.0.1", port)) == 0:
            raise RuntimeError(f"Port {port} is already in use. Stop the local app first.")


@contextmanager
def running(command, cwd, name, url, env=None):
    with (ARTIFACTS / f"{name}.log").open("w", encoding="utf-8") as log:
        process = subprocess.Popen(command, cwd=cwd, env=env, stdout=log,
                                   stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise RuntimeError(f"{name} exited; inspect {log.name}")
                try:
                    if status(url) == 200:
                        break
                except (URLError, TimeoutError, OSError):
                    pass
                time.sleep(0.2)
            else:
                raise RuntimeError(f"{name} failed to become ready; inspect {log.name}")
            yield process
        finally:
            stop(process)


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=10)


def host_environment(name):
    return {**os.environ, "ASPNETCORE_ENVIRONMENT": name,
            "DOTNET_ENVIRONMENT": name}


def start_host(name, log_name):
    ensure_free(5080)
    return running(["dotnet", str(DLL)], HOST, log_name,
                   f"{HOST_URL}/health", host_environment(name))


def verify_studio_build(page, expect):
    expect(
        page.get_by_role("button", name="Character and look", exact=True),
        "Studio preview is missing the current pages. Run npm run build in src/Companion.Web.",
    ).to_be_visible(timeout=10000)


def open_page(page, name):
    page.get_by_role("navigation", name="Pages").get_by_role("button", name=name, exact=True).click()


def open_simulation(page):
    open_page(page, "Settings")
    page.get_by_text("Practice without the robot", exact=True).click()


def fits(page, expect, width, label):
    page.set_viewport_size({"width": width, "height": 780})
    for name in PAGES:
        open_page(page, name)
        expect(page.get_by_role("heading", name=name, exact=True, level=1)).to_be_visible()
        require(page.evaluate("document.documentElement.scrollWidth <= innerWidth"), f"{label}: {name} fits {width} px")
    page.set_viewport_size({"width": 1280, "height": 900})


def verify_idle_suppression(page, expect):
    with page.expect_response(
        lambda response: response.url == f"{STUDIO_URL}/api/sim/events"
        and response.request.method == "POST"
    ) as pending:
        page.get_by_role("button", name="Check idle behavior", exact=True).click()
    response = pending.value
    require(response.status == 200, "Immediate idle probe returned HTTP 200")
    event = response.request.post_data_json
    result = response.json()
    outcome = result.get("outcome")
    command_present = result.get("command") is not None
    print(f"Idle probe: outcome={outcome}, command_present={command_present}, "
          f"event_id={result.get('eventId')}", flush=True)
    require(event.get("type") == "simulation.idle_check"
            and result.get("eventId") == event.get("id")
            and result.get("correlationId") == event.get("correlationId"),
            "Idle response matches the submitted event")
    require(outcome == "suppressed" and "command" in result and not command_present,
            "Immediate idle probe is suppressed without a command")
    receipt = page.locator(".event-receipt")
    expect(receipt.get_by_text(event["id"], exact=True)).to_be_visible()
    expect(
        receipt.get_by_text("Idle check blocked by policy or timing.", exact=True),
        "Host suppressed the idle probe, but Studio did not render the expected diagnostic.",
    ).to_be_visible()


def browser_checks(playwright):
    from playwright.sync_api import expect

    browser = playwright.chromium.launch()
    context = browser.new_context(viewport={"width": 1280, "height": 900},
                                  reduced_motion="reduce")
    page = context.new_page()
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    try:
        with start_host("Development", "development") as host:
            page.goto(STUDIO_URL, wait_until="domcontentloaded")
            verify_studio_build(page, expect)
            expect(page.get_by_text("Physical controls disabled", exact=True)).to_be_visible(timeout=10000)
            for action in ("Arm display", "Greet"):
                expect(page.get_by_role("button", name=action, exact=True)).to_be_disabled()
            expect(page.get_by_role("checkbox", name="Show conversation emotions on the robot")).to_be_disabled()
            open_page(page, "Emotions")
            expect(page.locator(".emotion")).to_have_count(14)
            page.get_by_role("button", name="Also on the robot", exact=True).click()
            expect(page.locator(".emotion:enabled")).to_have_count(0)
            page.get_by_role("button", name="Only on the PC", exact=True).click()
            open_page(page, "Checks")
            expect(page.get_by_role("button", name="Check connection", exact=True)).to_be_visible()
            expect(page.locator("#test-photo")).to_be_hidden()
            page.get_by_text("Only when needed", exact=True).click()
            expect(page.locator("#test-photo")).to_be_visible()
            open_page(page, "Companion")
            print("PASS: Built preview cannot activate physical operator controls")
            expect(page.get_by_text("Connected", exact=True)).to_be_visible(timeout=15000)
            expect(page.get_by_role("meter", name="Mood")).to_have_attribute("value", "50")
            open_page(page, "Character and look")
            expect(page.locator("#profile-title")).to_have_text("Personality profile")
            expect(page.locator(".trait-list meter")).to_have_count(10)
            print("PASS: Built Studio connects to Development and reads actual personality")

            open_simulation(page)
            touch = page.get_by_role("button", name="Pet the companion", exact=True)
            touch.click()
            expect(page.get_by_role("meter", name="Mood")).to_have_attribute("value", "58")
            expect(page.locator("canvas")).to_have_attribute("aria-label", "Simulated face: Affection")
            expect(page.locator("canvas")).to_have_attribute("aria-label", "Simulated face: Calm", timeout=6000)
            verify_idle_suppression(page, expect)
            print("PASS: Touch, command expiry and immediate idle suppression in real browser")

            open_page(page, "Conversation")
            draft = page.get_by_role("textbox", name="Write a message…")
            send = page.get_by_role("button", name="Send", exact=True)
            for text, locale in [("Привіт, як справи?", "uk-UA"),
                                 ("Cześć, jak się masz?", "pl-PL"),
                                 ("Hello, how are you?", "en-US"), ("OK", "en-US")]:
                draft.fill(text)
                send.click()
                expect(page.locator(".dialog-reply").last).to_have_attribute("lang", locale)
                expect(draft).to_have_value("")
            expect(page.locator(".dialog-reply")).to_have_count(4)
            page.get_by_label("Reply language").select_option("polish")
            page.get_by_label("Practice language").select_option("uk-UA")
            draft.fill("Hello, how are you?")
            send.click()
            expect(page.locator(".dialog-reply")).to_have_count(5)
            expect(page.locator(".dialog-reply").last).to_have_attribute("lang", "pl-PL")
            print("PASS: UK/PL/EN dialogue, continuity and explicit override")

            page.get_by_role("button", name="Mute", exact=True).click()
            expect(page.get_by_role("button", name="Unmute", exact=True)).to_be_visible()
            draft.fill("Hello")
            expect(send).to_be_disabled()
            page.get_by_role("button", name="STOP", exact=True).click()
            expect(page.get_by_role("button", name="Resume output", exact=True)).to_be_enabled()
            expect(page.locator(".dialog-side")).to_be_visible()
            page.get_by_role("button", name="Unmute", exact=True).click()
            expect(page.get_by_role("button", name="Mute", exact=True)).to_be_visible()
            expect(send).to_be_disabled()
            page.get_by_role("button", name="Resume output", exact=True).click()
            expect(send).to_be_enabled()
            page.get_by_role("button", name="STOP", exact=True).click()
            open_simulation(page)
            expect(touch).to_be_disabled()
            page.get_by_role("button", name="Resume output", exact=True).click()
            expect(touch).to_be_enabled()
            print("PASS: Mute, Stop, Unmute and Resume retain host policy")

            fits(page, expect, 320, "English")
            open_page(page, "Settings")
            page.get_by_label("Interface language").select_option("pl-PL")
            expect(page.locator("html")).to_have_attribute("lang", "pl-PL")
            for lang in ("pl-PL", "uk-UA"):
                page.locator(".locale select").select_option(lang)
                expect(page.locator("html")).to_have_attribute("lang", lang)
                page.set_viewport_size({"width": 320, "height": 780})
                for index in range(len(PAGES)):
                    page.locator(".hub-nav button").nth(index).click()
                    require(page.evaluate("document.documentElement.scrollWidth <= innerWidth"), f"{lang}: page {index + 1} fits 320 px")
                page.set_viewport_size({"width": 1280, "height": 900})
            page.locator(".locale select").select_option("en-US")
            expect(page.locator("html")).to_have_attribute("lang", "en-US")
            open_page(page, "Character and look")
            page.get_by_role("button", name="Soft", exact=True).click()
            page.get_by_role("button", name="Face color: #8AA4FF", exact=True).click()
            page.reload(wait_until="domcontentloaded")
            expect(page.get_by_role("button", name="Soft", exact=True)).to_have_attribute("aria-pressed", "true")
            expect(page.get_by_role("button", name="Face color: #8AA4FF", exact=True)).to_have_attribute("aria-pressed", "true")
            page.get_by_role("button", name="Reset look", exact=True).click()
            expect(page.get_by_role("button", name="Dot matrix", exact=True)).to_have_attribute("aria-pressed", "true")
            print("PASS: Every page fits 320 px in three languages; face style and color are remembered")
            page.get_by_role("button", name="Emotions", exact=True).focus()
            page.keyboard.press("Enter")
            expect(page.get_by_role("heading", name="Simulated face")).to_be_visible()
            page.get_by_role("button", name="Sad", exact=True).click()
            canvas = page.locator("canvas")
            expect(canvas).to_have_attribute("aria-label", "Simulated face: Sad")
            before = canvas.evaluate("node => node.toDataURL()")
            page.wait_for_timeout(300)
            require(before == canvas.evaluate("node => node.toDataURL()"), "Reduced-motion canvas stays static")
            # CI has no installed speech models. Exercise browser decoding and
            # playback with the tracked synthetic WAVs at the API boundary.
            samples = {locale: WEB / f"src/assets/speech/{locale}.wav"
                       for locale in ("en-US", "pl-PL")}
            sample_requests = []

            def serve_sample(route):
                locale = route.request.url.rsplit("/", 1)[-1]
                if route.request.method != "POST" or locale not in samples:
                    route.abort()
                    return
                sample_requests.append(locale)
                route.fulfill(status=200, content_type="audio/wav", path=str(samples[locale]))

            page.route("**/api/voice/*", serve_sample)
            for locale in samples:
                page.get_by_label("Sample language").select_option(locale)
                page.get_by_role("button", name="Play voice sample", exact=True).click()
                expect(page.get_by_text("Playing local sample…", exact=True)).to_be_visible(timeout=5000)
                page.get_by_role("button", name="Stop", exact=True).click()
                expect(page.get_by_role("button", name="Play voice sample", exact=True)).to_be_enabled()
            require(sample_requests == ["en-US", "pl-PL"], "Both voice preview requests use the selected locale")
            page.unroute("**/api/voice/*", serve_sample)
            print("PASS: Both checked-in synthetic audio fixtures play and stop via browser")
            page.set_viewport_size({"width": 320, "height": 780})
            require(page.evaluate("document.documentElement.scrollWidth <= innerWidth"), "Emotions fits 320 px")
            page.set_viewport_size({"width": 1280, "height": 900})
            open_page(page, "Conversation")
            expect(page.get_by_text("Connected", exact=True)).to_be_visible()
            expect(page.locator(".dialog-reply")).to_have_count(0)
            expect(page.locator("canvas")).to_have_attribute("aria-label", "Simulated face: Calm")
            print("PASS: Keyboard activation, local lab isolation and session reset")

            draft.fill("Hello, how are you?")
            send.click()
            expect(page.locator(".dialog-reply")).to_have_count(1)
            draft.fill("Offline draft")
            expect(send).to_be_enabled()
            stop(host)
            expect(page.get_by_text("Host unavailable", exact=True).first).to_be_visible(timeout=15000)
            expect(send).to_be_disabled()
            clear = page.get_by_role("button", name="Clear session")
            expect(clear).to_be_enabled()
            clear.click()
            expect(page.locator(".dialog-reply")).to_have_count(0)
            expect(draft).to_have_value("")
            with start_host("Development", "recovery"):
                expect(page.get_by_text("Connected", exact=True)).to_be_visible(timeout=40000)
                draft.fill("Hello")
                expect(send).to_be_enabled()
                expect(page.locator("canvas")).to_have_attribute("aria-label", "Simulated face: Calm")
                expect(page.locator(".dialog-reply")).to_have_count(0)
                page.screenshot(path=str(ARTIFACTS / "studio.png"), full_page=True)
            print("PASS: Offline Clear Session and automatic reconnect")
        require(not errors, f"No browser page errors: {errors}")
    except Exception:
        try:
            receipt = page.locator(".event-receipt")
            if receipt.count() == 1:
                print(f"Last event receipt:\n{receipt.inner_text(timeout=1000)}", flush=True)
        except Exception:
            pass
        try:
            page.screenshot(path=str(ARTIFACTS / "failure.png"), full_page=True, timeout=5000)
        except Exception:
            pass
        raise
    finally:
        context.close()
        browser.close()


def production_checks():
    with start_host("Production", "production"):
        require(status(f"{HOST_URL}/health") == 200, "Production health responds")
        for path, method in [("/api/state", "GET"), ("/api/personality", "GET"),
                             ("/api/sim/events", "POST"), ("/api/chat", "POST"),
                             ("/api/physical-device/status", "GET")]:
            require(status(f"{HOST_URL}{path}", method) == 404,
                    f"Production does not expose {method} {path}")
            require(status(f"{HOST_URL}{path}", method, STUDIO_URL) == 403,
                    f"Production rejects Studio origin for {path}")


def main():
    from playwright.sync_api import sync_playwright

    for path in (DLL, VITE, WEB / "dist/index.html",
                 WEB / "src/assets/speech/en-US.wav",
                 WEB / "src/assets/speech/pl-PL.wav"):
        if not path.is_file():
            raise RuntimeError(f"Missing {path}. Check the fixtures and build Release host and Studio first.")
    ensure_free(5080)
    ensure_free(4173)
    ARTIFACTS.mkdir(parents=True, exist_ok=True)
    with running(["node", str(VITE), "preview"], WEB, "studio", STUDIO_URL):
        with sync_playwright() as playwright:
            browser_checks(playwright)
    production_checks()
    print("I-005.6 browser and Production isolation checks passed.", flush=True)


if __name__ == "__main__":
    main()
