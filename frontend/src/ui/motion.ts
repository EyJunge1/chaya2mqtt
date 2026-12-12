import { cubicOut } from "svelte/easing";
import { slide } from "svelte/transition";

function canAnimate(node: HTMLElement): boolean {
  return (
    typeof node.animate === "function" &&
    !window.matchMedia?.("(prefers-reduced-motion: reduce)").matches
  );
}

export function revealDetails(node: HTMLElement) {
  return canAnimate(node) ? slide(node, { duration: 190, easing: cubicOut }) : { duration: 0 };
}

export function pulseCounter(node: HTMLElement | undefined) {
  if (!node || !canAnimate(node)) return;
  for (const animation of node.getAnimations?.() ?? []) animation.cancel();
  node.animate([{ scale: "1" }, { scale: "1.12", offset: 0.4 }, { scale: "1" }], {
    duration: 220,
    easing: "ease-out",
  });
}
