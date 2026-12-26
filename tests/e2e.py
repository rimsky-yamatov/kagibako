import os, subprocess, tempfile
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
PW = "password123456"
os.chdir(tempfile.mkdtemp())
data = os.urandom(70000)
open("data.bin", "wb").write(data)
open("key.bin", "wb").write(os.urandom(999))

def cli(exe, mode, src, dst, key):
    if os.path.exists(dst): os.remove(dst)
    subprocess.run([os.path.join(ROOT, exe), mode, src, dst, *key], check=True, capture_output=True,
                   input=(PW + "\n") * (2 if mode == "e" else 1), text=True)

def check(page, exe):
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto("file://" + os.path.join(ROOT, "docs", exe + ".html"))
    def run(button):
        page.click("#" + button)
        page.wait_for_selector("#enc:enabled", timeout=120000)
    page.fill("#pw", PW); page.fill("#pw2", PW)
    page.fill("#in", "日本語😀\nabc"); run("enc")
    page.fill("#in", page.input_value("#out")); run("dec")
    assert page.input_value("#out") == "日本語😀\nabc"
    for key in [[], ["key.bin"]]:
        page.set_input_files("#kf", key)
        page.set_input_files("#file", "data.bin")
        with page.expect_download() as d: run("fenc")
        d.value.save_as("enc")
        cli(exe, "d", "enc", "dec", key)
        assert open("dec", "rb").read() == data
        cli(exe, "e", "data.bin", "cenc", key)
        page.set_input_files("#file", "cenc")
        with page.expect_download() as d: run("fdec")
        d.value.save_as("dec2")
        assert open("dec2", "rb").read() == data
    assert not errors, errors
    print(exe, "OK")

with sync_playwright() as p:
    browser = p.chromium.launch()
    for name in ["kagibako", "kagibako-flash"]:
        check(browser.new_page(accept_downloads=True), name)
    browser.close()
