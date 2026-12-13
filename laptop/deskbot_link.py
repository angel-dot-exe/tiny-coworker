#!/usr/bin/env python3
"""Desk bot laptop link: tells the round bot what you're doing on the laptop, over the USB cable.

  working (code, docs, Jira, Claude...)   -> bot is happy
  doom-scrolling (Instagram, Shorts, X...) -> bot goes pouty, and starts crying after CRY_AFTER seconds
  away from the laptop for AWAY_AFTER s    -> bot falls asleep
  laptop asleep / lid closed / script off  -> bot falls asleep by itself (no message for 12 s)
  anything else                            -> bot does its own cute moods

Run:   python3 laptop/deskbot_link.py          (Ctrl+C to stop)
Test:  python3 laptop/deskbot_link.py --dry    (prints what it sees, no bot needed)

First run: macOS asks to let Terminal control System Events and your browser. Click OK, or it can't see
which site you're on.
"""
import glob, os, re, subprocess, sys, termios, time

# ---- edit these lists to match how you use your laptop ----
DOOM_SITES = ["instagram.com", "youtube.com/shorts", "x.com", "twitter.com", "reddit.com",
              "facebook.com", "tiktok.com", "9gag.com"]
DOOM_APPS = ["Instagram"]
WORK_SITES = ["github.com", "atlassian.net", "docs.google.com", "claude.ai", "notion.so",
              "stackoverflow.com", "localhost", "chatgpt.com", "figma.com"]
WORK_APPS = ["Code", "Visual Studio Code", "Cursor", "Terminal", "iTerm2", "Arduino IDE", "Xcode",
             "Claude", "Notion", "Slack", "Microsoft Teams", "Edits", "Pages", "Numbers", "Keynote"]
BROWSERS = {"Brave Browser": "tab", "Google Chrome": "tab", "Arc": "tab", "Microsoft Edge": "tab",
            "Safari": "doc"}
CRY_AFTER = 60      # seconds of doom-scrolling before the pout turns into crying
AWAY_AFTER = 300    # seconds with no keyboard/mouse before the bot naps
TICK = 2            # seconds between updates (the bot sleeps if it hears nothing for 12 s)

DRY = "--dry" in sys.argv


def osa(script):
    try:
        r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True, timeout=3)
        return r.stdout.strip()
    except Exception:
        return ""


def front_app():
    return osa('tell application "System Events" to get name of first application process whose frontmost is true')


def browser_url(app):
    kind = BROWSERS.get(app)
    if kind == "tab":
        return osa(f'tell application "{app}" to get URL of active tab of front window')
    if kind == "doc":
        return osa(f'tell application "{app}" to get URL of front document')
    return ""


def idle_seconds():
    try:
        out = subprocess.run(["ioreg", "-c", "IOHIDSystem"], capture_output=True, text=True, timeout=3).stdout
        m = re.search(r'"HIDIdleTime" = (\d+)', out)
        return int(m.group(1)) / 1e9 if m else 0
    except Exception:
        return 0


def classify():
    if idle_seconds() > AWAY_AFTER:
        return "away", ""
    app = front_app()
    url = browser_url(app).lower()
    if app in DOOM_APPS or any(s in url for s in DOOM_SITES):
        return "doom", app + " " + url
    if app in WORK_APPS or any(s in url for s in WORK_SITES):
        return "work", app + " " + url
    return "other", app + " " + url


def open_bot():
    ports = (glob.glob("/dev/cu.usbserial-*") + glob.glob("/dev/cu.SLAB_USBtoUART*")
             + glob.glob("/dev/cu.wchusbserial*"))
    if not ports:
        return None
    # open without touching DTR/RTS so the ESP32 doesn't reset, and don't hang up on close
    fd = os.open(ports[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = 0; a[1] = 0; a[3] = 0
    a[2] = (termios.CS8 | termios.CLOCAL | termios.CREAD) & ~termios.HUPCL
    a[4] = a[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, a)
    return fd


def main():
    fd = None
    doom_since = None
    last_shown = None
    print("desk bot link running" + (" (dry run, nothing sent)" if DRY else "") + " - Ctrl+C to stop")
    while True:
        state, what = classify()
        if state == "doom":
            doom_since = doom_since or time.time()
            mood = "sad" if time.time() - doom_since > CRY_AFTER else "pouty"
        else:
            doom_since = None
            mood = {"work": "happy", "away": "sleeping"}.get(state, "normal")

        if (mood, state) != last_shown:
            print(time.strftime("%H:%M:%S"), f"{state:5} -> {mood:8}", what[:70])
            last_shown = (mood, state)

        if not DRY:
            if fd is None:
                fd = open_bot()
                if fd is None and last_shown != "noport":
                    print("bot not plugged in, retrying every few seconds...")
                    last_shown = "noport"
            if fd is not None:
                try:
                    os.write(fd, f"M {mood}\n".encode())
                    try:
                        os.read(fd, 4096)                # drain the bot's own log lines
                    except BlockingIOError:
                        pass
                except OSError:
                    os.close(fd); fd = None          # unplugged: try again next tick
        time.sleep(TICK)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nstopped - the bot will fall asleep in about 12 s")
