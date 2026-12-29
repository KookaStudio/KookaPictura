import { test } from "node:test";
import assert from "node:assert/strict";
import { createRequire } from "node:module";

const { pickAssets, releaseDate } = createRequire(import.meta.url)("../site/download.js");

const base = "https://github.com/KookaStudio/KookaPictura/releases/download/v0.2.0/";
const names = [
  "kooka-pictura_0.2.0_amd64.snap",
  "KookaPictura-0.2.0-1.x86_64.rpm",
  "KookaPictura-0.2.0-macOS.dmg",
  "KookaPictura-0.2.0-windows-x64-portable.zip",
  "KookaPictura-0.2.0-windows-x64-setup.exe",
  "KookaPictura-0.2.0-x86_64.AppImage",
  "KookaPictura-0.2.0-x86_64.flatpak",
  "KookaPictura_0.2.0_amd64.deb",
];
const assets = names.map((name) => ({ name, browser_download_url: base + name }));

test("classifies the v0.2.0 assets", () => {
  const p = pickAssets(assets);
  assert.deepEqual(p.linux.map((l) => l.label), ["rpm", "deb", "AppImage", "snap", "flatpak"]);
  assert.equal(p.macos.url, base + "KookaPictura-0.2.0-macOS.dmg");
  assert.equal(p.windows.url, base + "KookaPictura-0.2.0-windows-x64-setup.exe");
});

test("lists the x86_64 and ARM64 AppImages separately", () => {
  const arm = { name: "KookaPictura-0.2.0-aarch64.AppImage" };
  arm.browser_download_url = base + arm.name;
  const p = pickAssets([arm, ...assets]);
  const appimages = p.linux.filter((l) => l.label.startsWith("AppImage"));
  assert.deepEqual(
    appimages.map((l) => [l.label, l.name]),
    [
      ["AppImage", "KookaPictura-0.2.0-x86_64.AppImage"],
      ["AppImage (ARM64)", "KookaPictura-0.2.0-aarch64.AppImage"],
    ],
  );
});

test("lists the x86_64 and ARM64 deb and rpm separately", () => {
  const arm = ["KookaPictura-0.2.0-1.aarch64.rpm", "KookaPictura_0.2.0_arm64.deb"].map(
    (name) => ({ name, browser_download_url: base + name }),
  );
  const p = pickAssets([...arm, ...assets]);
  const packages = p.linux.filter((l) => /^(rpm|deb)/.test(l.label));
  assert.deepEqual(
    packages.map((l) => [l.label, l.name]),
    [
      ["rpm", "KookaPictura-0.2.0-1.x86_64.rpm"],
      ["rpm (ARM64)", "KookaPictura-0.2.0-1.aarch64.rpm"],
      ["deb", "KookaPictura_0.2.0_amd64.deb"],
      ["deb (ARM64)", "KookaPictura_0.2.0_arm64.deb"],
    ],
  );
});

test("gives the unsigned snap its install command and no other format one", () => {
  const p = pickAssets(assets);
  const withCommand = p.linux.filter((l) => l.command);
  assert.deepEqual(withCommand.map((l) => l.label), ["snap"]);
  assert.equal(
    withCommand[0].command,
    "sudo snap install --dangerous ./kooka-pictura_0.2.0_amd64.snap",
  );
});

test("omits a format missing from the release", () => {
  const p = pickAssets(assets.filter((a) => !a.name.endsWith(".snap")));
  assert.ok(!p.linux.some((l) => l.label === "snap"));
});

test("returns nothing for an empty asset list", () => {
  const p = pickAssets([]);
  assert.deepEqual(p, { linux: [], macos: null, macosIntel: null, windows: null, windowsPortable: null });
});

test("offers the Windows portable archive beside the installer", () => {
  const p = pickAssets(assets);
  assert.equal(p.windowsPortable.name, "KookaPictura-0.2.0-windows-x64-portable.zip");
  assert.equal(p.windowsPortable.url, base + "KookaPictura-0.2.0-windows-x64-portable.zip");
});

test("formats the release date in UTC and skips a missing one", () => {
  assert.equal(releaseDate("2026-12-12T05:22:29Z"), "December 12, 2026");
  assert.equal(releaseDate(undefined), "");
});

test("picks each Mac's DMG, whatever order the assets are listed in", () => {
  const name = "KookaPictura-0.2.0-macOS-x86_64.dmg";
  const p = pickAssets([{ name, browser_download_url: base + name }, ...assets]);
  assert.equal(p.macos.name, "KookaPictura-0.2.0-macOS.dmg");
  assert.equal(p.macosIntel.name, name);
});
