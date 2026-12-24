#include "../Game.hpp"
#include "../field/FieldView.hpp"
#include "../model/Localization.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include "UiFrame.hpp"
#include "TitleScene.hpp"
#include "OpeningScene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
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

sf::Text label(const sf::Font& font, const std::string& key, unsigned fontSize)
{
	const auto value = localizedText(key);
	sf::Text text(font, sf::String::fromUtf8(value.begin(), value.end()), fontSize);
	text.setLetterSpacing(1.18f);
	const auto center = text.getLocalBounds().getCenter();
	text.setOrigin({ std::round(center.x), std::round(center.y) });
	return text;
}

void drawButton(sf::RenderTarget& target, sf::Text& text, sf::FloatRect rect, bool selected, bool pressed, const TitleStyle& style)
{
	if (pressed) rect.position.y += 3.f;
	const auto center = rect.getCenter();
	UiFrameStyle frame;
	const auto& colors = selected ? style.selected : style.normal;
	frame.top = colors.top;
	frame.bottom = colors.bottom;
	frame.shadow = style.shadow;
	frame.shadowStroke = 0.f;
	frame.shadowOffset = { 0.f, 5.f };
	drawUiFrame(target, frame, rect, 18.f, colors.edge, 2.f);
	frame.top = frame.bottom = frame.shadow = sf::Color::Transparent;
	drawUiFrame(target, frame, { rect.position + sf::Vector2f{ 6.f, 6.f }, rect.size - sf::Vector2f{ 12.f, 12.f } },
		14.f, colors.inset, 1.f);
	if (style.showStars)
	{
		const float half = rect.size.x * .5f;
		for (const float side : { -1.f, 1.f })
		{
			drawUiStar(target, center + sf::Vector2f{ side * (half - 47.f), 0.f }, selected ? 14.f : 9.f, colors.accent);
			drawUiStar(target, center + sf::Vector2f{ side * (half - 31.f), -7.f }, 4.f, colors.accent);
			if (selected) drawUiStar(target, center + sf::Vector2f{ side * half, 0.f }, 19.f, style.selectedStar);
		}
	}
	text.setPosition(center);
	text.setFillColor(colors.text);
	target.draw(text);
}

class TitleMenu
{
public:
	TitleMenu(const sf::Font& font, const TitleStyle& style)
		: style_(style), labels_(makeLabels(font)) {}

	void refreshLanguage(const sf::Font& font) { labels_ = makeLabels(font); }

	sf::FloatRect button(Choice choice) const
	{
		return { style_.buttonOrigin + sf::Vector2f{ 0.f, style_.buttonStep * static_cast<int>(choice) }, style_.buttonSize };
	}

	void draw(sf::RenderTarget& target)
	{
		for (auto choice : choices)
			drawButton(target, labels_[static_cast<int>(choice)], button(choice), choice == selected_, choice == armed_, style_);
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
	std::array<sf::Text, choices.size()> makeLabels(const sf::Font& font) const
	{
		return { label(font, "ui.saveLoad.labels.load", style_.fontSize), label(font, "ui.title.newGame", style_.fontSize),
			label(font, "ui.menu.settings", style_.fontSize), label(font, "ui.title.quit", style_.fontSize) };
	}
	const TitleStyle& style_;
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
	TitleScene scene(path.parent_path(), canvas, dialogueFont_, menu_.uiResources());
	TitleMenu title(dialogueFont_, scene.style());
	auto changeLanguage = [&](const Language& language) {
		applyLanguage(language, window, !selfTest);
		scene.refreshLanguage(path.parent_path(), dialogueFont_);
		title.refreshLanguage(dialogueFont_);
		keys_.reset();
	};
	std::optional<OpeningScene> opening;
	auto prepareOpening = [&]() {
		const auto file = projectDirectory() / "maps" / "world" /
			("chapter" + std::to_string(maps_.currentChapter())) / "opening.json";
		try
		{
			if (std::filesystem::exists(file))
				opening.emplace(file, dialogueFont_, menu_.uiResources(), selfTest);
		}
		catch (const std::exception& error)
		{
			const auto message = file.generic_string() + ": " + error.what();
			if (selfTest) fail(message);
			Log::warning(message + ", starting without the opening");
		}
		return opening.has_value();
	};
	auto draw = [&](float seconds, float openingTime = 0.f) {
		const auto previous = window.getView();
		window.setView(titleView(window.getSize()));
		if (!opening || openingTime < opening->titleFade())
		{
			window.clear({ 6, 12, 32 });
			scene.draw(window, seconds, !menu_.isOpen());
			if (!menu_.isOpen()) title.draw(window);
		}
		if (opening) opening->draw(window, openingTime);
		window.setView(previous);
		if (menu_.isOpen()) menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
	};
	if (selfTest)
	{
		const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
		std::filesystem::create_directories(dir);
		auto preview = [&](const char* name, float seconds = 0.f, float openingTime = 0.f) {
			draw(seconds, openingTime);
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
				if (title.pointer(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, { -1, -1 } }, target) != Choice::None)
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
		if (prepareOpening())
		{
			preview("opening_fade.png", 0.f, opening->titleFade() * .5f);
			preview("opening_night.png", 0.f, opening->cardTime() * .34f);
			preview("opening_flight.png", 0.f, opening->cardTime() * .59f);
			preview("opening_peak.png", 0.f, opening->cardTime() * .71f);
			preview("opening_reaction.png", 0.f, opening->cardTime() * .88f);
			preview("opening_card.png", 0.f, opening->cardFadeOutTime());
			preview("opening_card_fading.png", 0.f, std::midpoint(opening->cardFadeOutTime(), opening->revealTime()));
			preview("opening_black.png", 0.f, opening->revealTime());
			preview("opening_reveal.png", 0.f, opening->duration());
			opening.reset();
		}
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
		for (int i = 0; i < 4; ++i)
		{
			press(KeyAction::MoveDown);
			press(KeyAction::MoveRight);
			press(KeyAction::Interact);
			menu_.applyDisplayRequest(window);
		}
		if (field_.shadowSettings() != ShadowSettings{ false, false, false, false }) fail("title shadow selection failed");
		preview("title_settings_solo.png");
		for (int i = 0; i < 4; ++i)
		{
			if (i) press(KeyAction::MoveUp);
			press(KeyAction::MoveLeft);
			press(KeyAction::Interact);
			menu_.applyDisplayRequest(window);
		}
		if (field_.shadowSettings() != ShadowSettings{}) fail("title shadow restore failed");
		field_.setCameraZoom(zoom);
		field_.setShowFollowers(true);
		const auto adjustVolume = [&](bool increase, int steps) {
			press(KeyAction::MoveRight);
			press(KeyAction::MoveRight);
			if (increase) press(KeyAction::MoveRight);
			for (int i = 0; i < steps; ++i) press(KeyAction::Interact);
		};
		for (int i = 0; i < 4; ++i) press(KeyAction::MoveDown);
		adjustVolume(false, 7);
		press(KeyAction::MoveDown);
		adjustVolume(false, 12);
		press(KeyAction::MoveLeft);
		press(KeyAction::Interact);
		press(KeyAction::MoveDown);
		adjustVolume(false, 14);
		menu_.applyDisplayRequest(window);
		if (menu_.uiResources().audioSettings() != AudioSettings{ true, 65, false, 40, true, 30 })
			fail("title sound settings failed");
		preview("title_settings_audio.png");
		press(KeyAction::MoveRight);
		for (int i = 0; i < 14; ++i) press(KeyAction::Interact);
		press(KeyAction::MoveUp);
		press(KeyAction::MoveLeft);
		press(KeyAction::Interact);
		adjustVolume(true, 12);
		press(KeyAction::MoveUp);
		adjustVolume(true, 7);
		menu_.applyDisplayRequest(window);
		if (menu_.uiResources().audioSettings() != AudioSettings{}) fail("title sound restore failed");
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
			if (prepareOpening())
			{
				preview("opening_card_translated.png", 0.f, opening->cardFadeOutTime());
				opening.reset();
			}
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
	float elapsed = 0.f, openingTime = 0.f;
	bool paused = false;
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
			if (opening)
			{
				if (event->is<sf::Event::FocusLost>() || event->is<sf::Event::FocusGained>())
				{
					paused = event->is<sf::Event::FocusLost>();
					opening->setPaused(paused);
					clock.restart();
				}
				continue;
			}
			if (menuWasOpen)
			{
				if (menu_.isOpen()) menu_.handleMouse(*event, window.getSize());
			}
			else if (choice == Choice::None) choice = title.pointer(*event, window);
		}
		const float seconds = clock.restart().asSeconds();
		if (opening)
		{
			// Only elapsed playback time can advance to the first story event.
			if (!paused) openingTime += seconds;
			if (openingTime >= opening->duration()) break;
			draw(elapsed + openingTime, openingTime);
			window.display();
			continue;
		}
		if (menuWasOpen)
		{
			menu_.updateOpen(keys_, seconds);
			menu_.flushPointerSound();
		}
		else
		{
			if (choice == Choice::None) choice = title.keyboard(keys_);
			if (choice == Choice::Quit) { window.close(); return false; }
			if (choice == Choice::NewGame)
			{
				menu_.playSound("confirm");
				if (!prepareOpening()) break;
				opening->start();
				clock.restart();
				continue;
			}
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
	// A key held through the opening must not repeat into the first line of the game.
	if (!keys_.held(KeyAction::Interact) && !keys_.held(KeyAction::Cancel)) window.setKeyRepeatEnabled(true);
	keys_.reset();
	menu_.onFocusLost();
	return true;
}
}
