import os, subprocess, tempfile
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
PW = "password123456"
os.chdir(tempfile.mkdtemp())
data = os.urandom(70000)
