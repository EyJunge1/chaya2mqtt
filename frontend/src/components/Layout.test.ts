import { cleanup, fireEvent, screen, within } from "@testing-library/svelte";
import { afterEach, describe, expect, it } from "vitest";
import { setLanguage } from "../i18n/store.ts";
import { renderApp } from "../test/renderApp.ts";
import LayoutHarness from "./Layout.test.svelte";

describe("Layout", () => {
  afterEach(() => {
    cleanup();
    try {
      localStorage?.removeItem("chaya2mqtt-sidebar-collapsed");
    } catch {
      /* ignore */
    }
  });

  it("shows Home and a fixed Settings group", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/", language: "en", props: { mode: "sta" } });
    expect(screen.getByRole("heading", { name: "Home" })).toBeInTheDocument();
    expect(screen.getByTestId("mobile-brand-home")).toHaveAttribute("href", "/");
    expect(screen.getAllByText("Home").length).toBeGreaterThan(0);
    expect(screen.getAllByText("Settings").length).toBeGreaterThan(0);
    expect(screen.getAllByText("Wi‑Fi").length).toBeGreaterThan(0);
    expect(screen.getAllByText("MQTT").length).toBeGreaterThan(0);
    expect(screen.queryByText("Pairing")).not.toBeInTheDocument();
    expect(screen.getAllByText("Device").length).toBeGreaterThan(0);
    expect(screen.getAllByText("Update").length).toBeGreaterThan(0);
    expect(screen.queryByText("Diagnostics")).not.toBeInTheDocument();
    expect(screen.queryByText("Live")).not.toBeInTheDocument();
    expect(screen.queryByLabelText("Language")).not.toBeInTheDocument();
    expect(screen.getAllByLabelText("GitHub project").length).toBeGreaterThan(0);
    expect(screen.getByText("content")).toBeInTheDocument();
  });

  it("shows a setup back control on the wifi testing page", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/wifi-testing", language: "en", props: { mode: "ap" } });
    expect(screen.getByTestId("wifi-test-back")).toHaveAttribute("href", "/");
    expect(screen.getByRole("button", { name: "Language" })).toBeVisible();
    expect(screen.queryByRole("button", { name: "Expand sidebar" })).not.toBeInTheDocument();
    expect(screen.getByRole("heading", { name: "Wi‑Fi test" })).toBeInTheDocument();
  });

  it("keeps all settings links visible and highlights only the current page", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/settings/device", language: "en", props: { mode: "sta" } });
    const group = within(screen.getByRole("group", { name: "Settings" }));
    expect(group.getByRole("heading", { name: "Settings" })).toBeVisible();
    expect(group.getAllByRole("link")).toHaveLength(4);
    expect(group.queryByRole("button")).not.toBeInTheDocument();
    expect(group.getByRole("link", { name: "Device" })).toHaveAttribute("aria-current", "page");
    expect(group.getByRole("link", { name: "MQTT" })).not.toHaveAttribute("aria-current");
  });

  it("shows reconnect banner only when live stream drops", () => {
    setLanguage("en");
    renderApp(LayoutHarness, {
      route: "/",
      language: "en",
      props: { mode: "sta", live: "reconnecting" },
    });
    expect(screen.getByText("Live connection interrupted — reconnecting…")).toBeInTheDocument();
  });

  it("hides sidebar chrome and titles setup with the app name", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/", language: "en", props: { mode: "ap" } });
    expect(screen.getByRole("heading", { name: "Chaya2MQTT" })).toBeInTheDocument();
    expect(screen.getByTestId("setup-brand-heart")).not.toHaveAttribute("href");
    expect(screen.queryByTestId("mobile-brand-home")).not.toBeInTheDocument();
    expect(screen.queryByTestId("sidebar-collapse-toggle")).not.toBeInTheDocument();
    expect(screen.queryByRole("navigation", { name: "Main navigation" })).not.toBeInTheDocument();
    expect(screen.queryByText("Home")).not.toBeInTheDocument();
    expect(screen.queryByText("MQTT")).not.toBeInTheDocument();
    expect(screen.queryByText("Update")).not.toBeInTheDocument();
    expect(screen.getAllByLabelText("Language").length).toBeGreaterThan(0);
    expect(screen.getAllByLabelText("GitHub project").length).toBeGreaterThan(0);
    expect(screen.getByTestId("header-bar")).toHaveClass("max-w-[calc(760px+3rem)]");
  });

  it("only frosts the sticky header while the content is scrolled", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/", language: "en", props: { mode: "sta" } });
    const header = screen.getByTestId("app-header");
    expect(header).toHaveClass("sticky", "bg-bg", "md:bg-workspace");

    const scroller = screen.getByTestId("content-scroll");
    Object.defineProperty(scroller, "scrollTop", { configurable: true, value: 24 });
    fireEvent.scroll(scroller);

    expect(header).toHaveClass("backdrop-blur-md", "md:supports-backdrop-filter:bg-workspace/75");

    Object.defineProperty(scroller, "scrollTop", { configurable: true, value: 0 });
    fireEvent.scroll(scroller);
    expect(header).not.toHaveClass("backdrop-blur-md");
  });

  it("keeps icon links available when the desktop sidebar is collapsed", () => {
    setLanguage("en");
    renderApp(LayoutHarness, { route: "/", language: "en", props: { mode: "sta" } });
    const toggle = screen.getByTestId("sidebar-collapse-toggle");
    expect(toggle).toHaveAttribute("aria-expanded", "true");
    const sidebar = screen.getByRole("complementary");
    fireEvent.click(toggle);
    expect(toggle).toHaveAttribute("aria-expanded", "false");
    expect(sidebar).toHaveClass("w-16");
    const mqtt = within(sidebar).getByRole("link", { name: "MQTT" });
    expect(mqtt).toHaveAttribute("href", "/mqtt");
    expect(mqtt.querySelector(".sidebar-label")).toHaveAttribute("aria-hidden", "true");
    expect(mqtt.querySelector(".sidebar-label")).toHaveClass("label-hidden");
    fireEvent.click(toggle);
    expect(toggle).toHaveAttribute("aria-expanded", "true");
    expect(mqtt.firstElementChild?.querySelector("svg")).toBeInTheDocument();
    expect(mqtt.querySelector(".sidebar-label")).not.toHaveClass("label-hidden");
  });
});
