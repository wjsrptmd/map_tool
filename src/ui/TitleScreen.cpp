#include "../Game.hpp"
#include "../field/FieldView.hpp"
#include "../model/Localization.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include "UiFrame.hpp"
#include "TitleScene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace maptool
{
namespace
{
constexpr sf::Vector2f canvas{ 1768.f, 1000.f };
enum class Choice { Load, NewGame, Settings, Quit, None };
constexpr std::array choices{ Choice::Load, Choice::NewGame, Choice::Settings, Choice::Quit };

sf::View titleView(sf::Vector2u size)
{
	sf::View view(canvas * 0.5f, canvas);
	view.setViewport(FieldViewTransform::fitViewport(size, canvas));
	return view;
}

sf::Text label(const sf::Font& font, const std::string& key)
{
	const auto value = localizedText(key);
	sf::Text text(font, sf::String::fromUtf8(value.begin(), value.end()), 34);
	text.setLetterSpacing(1.18f);
	const auto center = text.getLocalBounds().getCenter();
	text.setOrigin({ std::round(center.x), std::round(center.y) });
	return text;
}

void drawButton(sf::RenderTarget& target, sf::Text& text, sf::FloatRect rect, bool selected, bool pressed)
{
	if (pressed) rect.position.y += 3.f;
	const auto center = rect.getCenter();
	UiFrameStyle frame;
	frame.top = selected ? sf::Color(255, 248, 213) : sf::Color(26, 54, 102, 232);
	frame.bottom = selected ? sf::Color(247, 201, 112) : sf::Color(10, 23, 59, 239);
	frame.shadow = { 6, 12, 40, 92 };
	frame.shadowStroke = 0.f;
	frame.shadowOffset = { 0.f, 5.f };
	const auto gold = selected ? sf::Color(255, 243, 184) : sf::Color(235, 208, 149);
	drawUiFrame(target, frame, rect, 18.f, gold, 2.f);
	frame.top = frame.bottom = frame.shadow = sf::Color::Transparent;
	drawUiFrame(target, frame, { rect.position + sf::Vector2f{ 6.f, 6.f }, rect.size - sf::Vector2f{ 12.f, 12.f } },
		14.f, selected ? sf::Color(153, 95, 33, 160) : sf::Color(154, 199, 244, 86), 1.f);

	const auto accent = selected ? sf::Color(159, 100, 33) : gold;
	for (const float side : { -1.f, 1.f })
	{
		drawUiStar(target, center + sf::Vector2f{ side * 149.f, 0.f }, selected ? 14.f : 9.f, accent);
		drawUiStar(target, center + sf::Vector2f{ side * 165.f, -7.f }, 4.f, accent);
		if (selected)
			drawUiStar(target, center + sf::Vector2f{ side * 196.f, 0.f }, 19.f, { 255, 249, 204 });
	}
	text.setPosition(center);
	text.setFillColor(selected ? sf::Color(22, 36, 70) : sf::Color(255, 249, 225));
	target.draw(text);
}

class TitleMenu
{
public:
	TitleMenu(const sf::Font& font, bool hasLogo)
		: hasLogo_(hasLogo), labels_(makeLabels(font)) {}

	void refreshLanguage(const sf::Font& font) { labels_ = makeLabels(font); }

	sf::FloatRect button(Choice choice) const
	{
		const sf::Vector2f first = hasLogo_ ? sf::Vector2f{ 184.f, 395.f } : sf::Vector2f{ 164.f, 274.f };
		return { first + sf::Vector2f{ 0.f, 96.f * static_cast<int>(choice) }, { 392.f, 78.f } };
	}

	void draw(sf::RenderTarget& target)
	{
		for (auto choice : choices)
			drawButton(target, labels_[static_cast<int>(choice)], button(choice), choice == selected_, choice == armed_);
	}

	Choice pointer(const sf::Event& event, const sf::RenderTarget& window)
	{
		auto hit = [&](sf::Vector2i pixel) {
			const auto size = window.getSize();
			if (!size.x || !size.y) return Choice::None;
			const auto point = window.mapPixelToCoords(pixel, titleView(size));
			for (auto choice : choices)
				if (button(choice).contains(point)) return choice;
			return Choice::None;
		};
		if (event.is<sf::Event::FocusLost>() || event.is<sf::Event::MouseLeft>()) armed_ = Choice::None;
		if (const auto* move = event.getIf<sf::Event::MouseMoved>())
		{
			const auto choice = hit(move->position);
			if (choice != Choice::None) selected_ = choice;
			if (choice != armed_) armed_ = Choice::None;
		}
		if (const auto* down = event.getIf<sf::Event::MouseButtonPressed>(); down && down->button == sf::Mouse::Button::Left)
		{
			armed_ = hit(down->position);
			if (armed_ != Choice::None) selected_ = armed_;
		}
		if (const auto* up = event.getIf<sf::Event::MouseButtonReleased>(); up && up->button == sf::Mouse::Button::Left)
		{
			const auto choice = std::exchange(armed_, Choice::None);
			if (choice == hit(up->position)) return choice;
		}
		return Choice::None;
	}

	Choice keyboard(const KeyManager& keys)
	{
		const int step = int(keys.pressed(KeyAction::MoveDown)) - int(keys.pressed(KeyAction::MoveUp));
		if (step)
		{
			armed_ = Choice::None;
			const int count = static_cast<int>(choices.size());
			selected_ = choices[(static_cast<int>(selected_) + step + count) % count];
		}
		if (keys.pressed(KeyAction::Interact))
		{
			armed_ = Choice::None;
			return selected_;
		}
		return Choice::None;
	}

	Choice selection() const { return selected_; }

private:
	static std::array<sf::Text, choices.size()> makeLabels(const sf::Font& font)
	{
		return { label(font, "ui.saveLoad.labels.load"), label(font, "ui.title.newGame"),
			label(font, "ui.menu.settings"), label(font, "ui.title.quit") };
	}
	bool hasLogo_;
	std::array<sf::Text, choices.size()> labels_;
	Choice selected_ = Choice::NewGame;
	Choice armed_ = Choice::None;
};
}

bool Game::showTitle(sf::RenderWindow& window, bool selfTest)
{
	const auto path = projectDirectory() / "ui" / "title.png";
	// Resource packs without title art start directly in the field.
	if (!std::filesystem::exists(path) || !menu_.available()) return true;
	TitleScene scene(path.parent_path(), canvas, dialogueFont_);
	TitleMenu title(dialogueFont_, scene.animated());
	auto changeLanguage = [&](const Language& language) {
		applyLanguage(language, window, !selfTest);
		scene.refreshLanguage(path.parent_path(), dialogueFont_);
		title.refreshLanguage(dialogueFont_);
		keys_.reset();
	};
	auto draw = [&](float seconds) {
		const auto previous = window.getView();
		window.clear({ 6, 12, 32 });
		window.setView(titleView(window.getSize()));
		scene.draw(window, seconds, !menu_.isOpen());
		if (!menu_.isOpen()) title.draw(window);
		window.setView(previous);
		if (menu_.isOpen()) menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
	};
	if (selfTest)
	{
		const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
		std::filesystem::create_directories(dir);
		auto preview = [&](const char* name, float seconds = 0.f) {
			draw(seconds);
			sf::Texture frame(window.getSize());
			frame.update(window);
			if (!frame.copyToImage().saveToFile(dir / name)) fail("cannot save title preview");
		};
		preview("title.png");
		if (scene.animated())
		{
			if (scene.hasStar())
			{
				preview("title_low.png", scene.periodSeconds() * .125f);
				preview("title_high.png", scene.periodSeconds() * .375f);
			}
			if (!scene.blinkTimes().empty())
			{
				const float start = scene.blinkTimes().front();
				preview("title_half.png", start + .025f);
				preview("title_blink.png", start + .08f);
			}
		}
		auto checkHits = [&](const sf::RenderTarget& target) {
			for (auto choice : choices)
			{
				const auto pos = target.mapCoordsToPixel(title.button(choice).getCenter(), titleView(target.getSize()));
				const sf::Event::MouseButtonPressed down{ sf::Mouse::Button::Left, pos };
				title.pointer(down, target);
				if (title.pointer(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, {} }, target) != Choice::None)
					fail("title button accepted a release outside its bounds");
				title.pointer(down, target);
				if (title.pointer(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, pos }, target) != choice)
					fail("title button hit test failed");
			}
		};
		checkHits(window);
		checkHits(sf::RenderTexture({ 800, 600 }));
		auto press = [&](KeyAction key) {
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{ keys_.binding(key) });
			if (!menu_.isOpen()) return title.keyboard(keys_);
			menu_.updateOpen(keys_, 0.f);
			return Choice::None;
		};
		press(KeyAction::MoveDown);
		if (press(KeyAction::Interact) != Choice::Load) fail("title navigation failed");
		menu_.openLoadOnly();
		const auto refresh = menu_.takeSaveRequest();
		if (!refresh || refresh->action != SaveAction::Refresh) fail("title did not request saves");
		std::vector<SaveSlotInfo> slots(3);
		menu_.setSaveSlots(slots);
		preview("title_load.png");
		press(KeyAction::Interact);
		if (menu_.takeSaveRequest()) fail("title attempted to use an empty save");
		slots[1].status = SlotStatus::Saved;
		menu_.setSaveSlots(slots);
		press(KeyAction::Interact);
		const auto load = menu_.takeSaveRequest();
		if (!load || load->slot != 2 || load->action != SaveAction::Load) fail("title load failed");
		slots[1].status = SlotStatus::Damaged;
		slots[1].hasBackup = true;
		menu_.setSaveSlots(slots);
		press(KeyAction::Interact);
		const auto backup = menu_.takeSaveRequest();
		if (!backup || backup->slot != 2 || backup->action != SaveAction::LoadBackup) fail("title backup failed");
		press(KeyAction::Cancel);
		if (menu_.isOpen()) fail("cannot return to title");
		menu_.setSaveSlots({});
		press(KeyAction::MoveDown);
		if (press(KeyAction::Interact) != Choice::NewGame) fail("cannot start from title");
		press(KeyAction::MoveDown);
		if (press(KeyAction::Interact) != Choice::Settings) fail("cannot reach title settings");
		menu_.openSettings();
		preview("title_settings.png");
		const auto oldSize = window.getSize();
		const auto oldPosition = window.getPosition();
		press(KeyAction::MoveDown);
		press(KeyAction::MoveDown);
		press(KeyAction::MoveRight);
		press(KeyAction::Interact);
		menu_.applyDisplayRequest(window);
		if (!menu_.fullscreen() || !menu_.isOpen()) fail("title fullscreen selection failed");
		preview("title_fullscreen.png");
		const auto zoom = field_.outdoorZoom();
		press(KeyAction::MoveDown);
		for (std::size_t i = 1; i < menu_.uiResources().cameraZoomPresets.size(); ++i) press(KeyAction::MoveLeft);
		press(KeyAction::Interact);
		menu_.applyDisplayRequest(window);
		if (field_.outdoorZoom() != menu_.uiResources().cameraZoomPresets.front()) fail("title zoom selection failed");
		press(KeyAction::MoveDown);
		press(KeyAction::MoveRight);
		press(KeyAction::Interact);
		menu_.applyDisplayRequest(window);
		if (field_.showFollowers()) fail("title follower selection failed");
		preview("title_settings_solo.png");
		field_.setCameraZoom(zoom);
		field_.setShowFollowers(true);
		press(KeyAction::Cancel);
		if (menu_.isOpen()) fail("cannot return to the fullscreen title");
		checkHits(window);
		menu_.openSettings();
		press(KeyAction::MoveDown);
		press(KeyAction::MoveDown);
		press(KeyAction::MoveLeft);
		press(KeyAction::Interact);
		menu_.applyDisplayRequest(window);
		if (menu_.fullscreen() || window.getSize() != oldSize || window.getPosition() != oldPosition)
			fail("title window placement was not restored");
		press(KeyAction::Cancel);
		if (menu_.isOpen()) fail("settings did not return to the title");
		// checkHits ends on Quit. Test the localized title without touching user settings.
		const auto& original = activeLanguage();
		for (const auto& language : availableLanguages())
		{
			if (language.code == original.code) continue;
			changeLanguage(language);
			if (activeLanguage().code != language.code) fail("title language switch failed");
			preview("title_translated.png");
			menu_.openSettings();
			preview("title_settings_translated.png");
			press(KeyAction::Cancel);
			changeLanguage(original);
			break;
		}
		if (press(KeyAction::Interact) != Choice::Quit) fail("cannot quit from title");
		keys_.reset();
		Log::info("title menu self-test passed");
		return true;
	}

	// Enter is an extra confirm key only when the player has not assigned it.
	bool enterConfirms = true;
	for (int i = 0; i < static_cast<int>(KeyAction::Count); ++i)
		if (keys_.binding(static_cast<KeyAction>(i)) == sf::Keyboard::Key::Enter) enterConfirms = false;
	window.setKeyRepeatEnabled(false);
	sf::Clock clock;
	float elapsed = 0.f;
	while (window.isOpen())
	{
		keys_.beginFrame();
		const bool menuWasOpen = menu_.isOpen();
		const auto previous = title.selection();
		Choice choice = Choice::None;
		while (const auto event = window.pollEvent())
		{
			if (event->is<sf::Event::Closed>()) { window.close(); return false; }
			if (event->is<sf::Event::FocusLost>()) menu_.onFocusLost();
			if (const auto* key = event->getIf<sf::Event::KeyPressed>(); enterConfirms && key && key->code == sf::Keyboard::Key::Enter)
				keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
			else if (const auto* key = event->getIf<sf::Event::KeyReleased>(); enterConfirms && key && key->code == sf::Keyboard::Key::Enter)
				keys_.handle(sf::Event::KeyReleased{ keys_.binding(KeyAction::Interact) });
			else keys_.handle(*event);
			if (menuWasOpen)
			{
				if (menu_.isOpen()) menu_.handleMouse(*event, window.getSize());
			}
			else if (choice == Choice::None) choice = title.pointer(*event, window);
		}
		const float seconds = clock.restart().asSeconds();
		if (menuWasOpen)
		{
			menu_.updateOpen(keys_, seconds);
			menu_.flushPointerSound();
		}
		else
		{
			if (choice == Choice::None) choice = title.keyboard(keys_);
			if (choice == Choice::Quit) { window.close(); return false; }
			if (choice == Choice::NewGame) { menu_.playSound("confirm"); break; }
			if (choice == Choice::Load) menu_.openLoadOnly();
			else if (choice == Choice::Settings) menu_.openSettings();
			else if (title.selection() != previous) menu_.playSound("move");
		}
		if (const auto request = menu_.takeSaveRequest())
		{
			if (request->action == SaveAction::Store) fail("cannot save from title");
			if (handleSaveRequest(*request)) break;
		}
		elapsed = std::fmod(elapsed + seconds, scene.periodSeconds());
		menu_.noteKeys(keys_);
		draw(elapsed);
		const auto* language = menu_.takeLanguageRequest();
		if (language) menu_.drawLanguageLoading(window);
		window.display();
		menu_.applyDisplayRequest(window);
		if (language)
		{
			changeLanguage(*language);
			clock.restart();
		}
	}
	window.setKeyRepeatEnabled(true);
	keys_.reset();
	menu_.onFocusLost();
	return true;
}
}
