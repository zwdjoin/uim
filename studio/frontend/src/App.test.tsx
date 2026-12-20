// @vitest-environment jsdom
import { it, expect, vi } from "vitest";
import {
  render,
  screen,
  act,
  fireEvent,
  waitFor,
} from "@testing-library/react";
import { App } from "./App";

it("等待 Worker 状态，未收到运行消息时不显示成功，断开后禁用操作", async () => {
  let socket!: WebSocket;
  vi.stubGlobal(
    "WebSocket",
    class {
      constructor() {
        socket = this as unknown as WebSocket;
      }
      close() {}
    },
  );
  vi.stubGlobal(
    "fetch",
    vi.fn(async () => Response.json([])),
  );
  const ui = render(<App />);
  try {
    await act(async () => {
      socket.onmessage!(
        new MessageEvent("message", {
          data: JSON.stringify({
            status: "loaded",
            instance: "test-instance",
            generation: 1,
            scenario: null,
          }),
        }),
      );
    });
    const start = screen.getByText("启动") as HTMLButtonElement;
    expect(start.disabled).toBe(false);
    fireEvent.click(start);
    await waitFor(() => expect(fetch).toHaveBeenCalledTimes(3));
    expect(screen.queryByText("已完成")).toBeNull();
    act(() => socket.onclose!(new CloseEvent("close")));
    expect(start.disabled).toBe(true);
    expect(screen.getByRole("alert").textContent).toContain("过期");
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});
