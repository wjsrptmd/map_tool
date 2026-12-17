#include "WindowPlacement.hpp"
#include "../util/Log.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <format>

namespace maptool
{
namespace
{
sf::Vector2i dimensions(const RECT& rect)
{
	return { static_cast<int>(rect.right - rect.left), static_cast<int>(rect.bottom - rect.top) };
}

sf::Vector2u fitClient(sf::Vector2u design, sf::Vector2i available)
{
	const double ratio = std::min({ 1., double(available.x) / design.x, double(available.y) / design.y });
	return { static_cast<unsigned>(std::max(1L, std::lround(design.x * ratio))),
		static_cast<unsigned>(std::max(1L, std::lround(design.y * ratio))) };
}
}

void placeStartupWindow(sf::WindowBase& window, sf::Vector2u design, bool selfTest)
{
	const auto hwnd = window.getNativeHandle();
	MONITORINFO monitor{ sizeof(MONITORINFO) };
	RECT initial{}, client{};
	if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)
		|| !GetWindowRect(hwnd, &initial) || !GetClientRect(hwnd, &client))
	{
		if (selfTest) fail("cannot measure startup window");
		Log::warning("cannot measure startup window, keeping the system placement");
		return;
	}

	// rcWork excludes the taskbar. Measure the real frame at the current DPI.
	const auto& work = monitor.rcWork;
	const auto frame = dimensions(initial) - dimensions(client);
	const auto available = dimensions(work) - frame;
	constexpr int margin = 8;
	const auto fitted = fitClient(design, available - sf::Vector2i{ 2 * margin, 2 * margin });
	if (window.getSize() != fitted) window.setSize(fitted);

	RECT outer{};
	if (!GetWindowRect(hwnd, &outer)) return;
	const auto offset = (dimensions(work) - dimensions(outer)) / 2;
	window.setPosition({ static_cast<int>(work.left) + offset.x, static_cast<int>(work.top) + offset.y });

	if (!GetWindowRect(hwnd, &outer)) return;
	Log::info(std::format("startup window [{},{}..{},{}] -> [{},{}..{},{}] client {}x{} work [{},{}..{},{}]",
		initial.left, initial.top, initial.right, initial.bottom, outer.left, outer.top, outer.right, outer.bottom,
		window.getSize().x, window.getSize().y, work.left, work.top, work.right, work.bottom));
	if (selfTest)
	{
		const auto left = outer.left - work.left, right = work.right - outer.right;
		const auto top = outer.top - work.top, bottom = work.bottom - outer.bottom;
		if (std::min({ left, right, top, bottom }) < 0 || std::abs(left - right) > 1 || std::abs(top - bottom) > 1)
			fail("startup window is not centered inside the monitor work area");
		if (fitClient({ 1600, 900 }, { 2400, 1200 }) != sf::Vector2u{ 1600, 900 }
			|| fitClient({ 1600, 900 }, { 1280, 800 }) != sf::Vector2u{ 1280, 720 }
			|| fitClient({ 1600, 900 }, { 1536, 720 }) != sf::Vector2u{ 1280, 720 })
			fail("startup window aspect fit failed");
	}
}

bool WindowMode::setFullscreen(sf::WindowBase& window, bool enabled)
{
	if (enabled == fullscreen_) return true;
	const auto hwnd = window.getNativeHandle();
	MONITORINFO monitor{ sizeof(MONITORINFO) };
	if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) return false;

	// Restore first so a maximized window retains its normal placement as well.
	const bool wasMaximized = IsZoomed(hwnd) != FALSE;
	if (wasMaximized) ShowWindow(hwnd, SW_RESTORE);
	RECT current{}, currentClient{};
	if (!GetWindowRect(hwnd, &current) || !GetClientRect(hwnd, &currentClient))
	{
		if (wasMaximized) ShowWindow(hwnd, SW_MAXIMIZE);
		return false;
	}
	const auto previousStyle = GetWindowLongPtrW(hwnd, GWL_STYLE);
	const auto previousSize = dimensions(current);
	const auto previousClient = sf::Vector2u(dimensions(currentClient));
	const auto& bounds = monitor.rcMonitor;
	const sf::Vector2i desktop{ static_cast<int>(bounds.left), static_cast<int>(bounds.top) };
	const auto pos = enabled ? desktop : position_;
	const auto size = enabled ? dimensions(bounds) : outerSize_;
	const auto client = enabled ? sf::Vector2u(size) : clientSize_;
	const LONG_PTR style = enabled ? (previousStyle & ~LONG_PTR(WS_OVERLAPPEDWINDOW)) | WS_POPUP
		: (previousStyle & ~LONG_PTR(WS_POPUP)) | WS_OVERLAPPEDWINDOW;
	constexpr UINT flags = SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
	if (!SetWindowLongPtrW(hwnd, GWL_STYLE, style)
		|| !SetWindowPos(hwnd, HWND_TOP, pos.x, pos.y, size.x, size.y, flags))
	{
		SetWindowLongPtrW(hwnd, GWL_STYLE, previousStyle);
		SetWindowPos(hwnd, nullptr, current.left, current.top, previousSize.x, previousSize.y, flags | SWP_NOZORDER);
		if (wasMaximized) ShowWindow(hwnd, SW_MAXIMIZE);
		return false;
	}

	// Synchronize SFML's cached client size before the next mouse hit test.
	if (window.getSize() != client) window.setSize(client);
	if (enabled)
	{
		maximized_ = wasMaximized;
		position_ = { static_cast<int>(current.left), static_cast<int>(current.top) };
		outerSize_ = previousSize;
		clientSize_ = previousClient;
	}
	else if (maximized_) ShowWindow(hwnd, SW_MAXIMIZE);
	fullscreen_ = enabled;
	Log::info(std::format("display mode {} {}x{}", enabled ? "fullscreen" : "windowed", client.x, client.y));
	return true;
}
}
