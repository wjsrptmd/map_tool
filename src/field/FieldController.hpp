#pragma once
#include "../Camera.hpp"
#include "FieldView.hpp"
#include "DialogueDelivery.hpp"
#include "../manager/DialogueManager.hpp"
#include "../manager/KeyManager.hpp"
#include "../manager/MapManger.hpp"
#include "../manager/ObjectManager.hpp"
#include "../render/ObjectShadows.hpp"
#include "../service/CharacterService.hpp"
#include "../service/Story.hpp"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace maptool
{
struct FieldUiStyle;

struct ObjectRenderState
{
	float alpha = 255.f;
};

// Field (and dialogue-on-field) frame: input, world update, and drawing.
// Game owns the managers and only switches modes; this controller runs while mode is Field or Dialogue.
class FieldController
{
public:
	FieldController(
		MapManger& maps,
		ObjectManager& objects,
		CharacterManager& characters,
		CharacterService& service,
		DialogueManager& dialogues,
		Camera& camera,
		sf::Font& dialogueFont);

	void onChapterOpened();
	void configureCameraZoom(const std::vector<float>& presets, float savedZoom);
	void setCameraZoom(float zoom);
	void setShowFollowers(bool visible) noexcept { showFollowers_ = visible; }
	bool showFollowers() const noexcept { return showFollowers_; }
	ShadowSettings& shadowSettings() noexcept { return shadowSettings_; }
	const ShadowSettings& shadowSettings() const noexcept { return shadowSettings_; }
	const ObjectShadows* objectShadows();
	void setOcclusionFade(std::uint8_t alpha, float fadeSpeed);
	void setDebugTools(bool enabled);
	float cameraZoom() const noexcept { return view_.cameraZoom(); }
	// Wheel movement follows the same ordered levels as the settings buttons.
	void adjustCameraZoomBySteps(int steps);
	void clearPlayerInput();
	void closeDialogue();
	void drawDialogue(sf::RenderTarget& out, const FieldUiStyle& style);
	float beginOpening(const StoryEvent& event);
	int openingFrame(const std::string& instance) const;
	void setStoryMarkers(std::vector<const StoryEvent*> markers, std::vector<const StoryEvent*> floorFeatures,
		std::set<std::string> openedChests);
	void setInterior(const std::string& backdrop);
	void beginDoorFade();
	bool transitioning() const { return doorFadeOut_ || doorOpacity_ > 0.f; }
	bool readyToEnter() const { return doorFadeOut_ && doorOpacity_ >= 1.f; }
	void finishDoorFade();
	void drawBattleLighting(sf::RenderTarget& target) const;
	void setSceneTint(sf::Color tint) { sceneTint_ = tint; }
	void setMapVisuals(const Atmosphere& atmosphere, bool fallback)
	{
		mapAtmosphere_ = atmosphere;
		worldFallback_ = fallback;
	}
	Cell storyTile(const StoryEvent& event) const;
	const StoryEvent* storyInteraction(bool interact);
	std::string stairSound(Cell from, Cell to) const;
	const sf::Texture& spriteTexture(const Animation& animation);
	void testInteriorView();
	void testSlopePicking() const;
	void testClickFloor(Cell target, const StoryEvent* guard = nullptr);
	bool testInteractionFocus(const StoryEvent& event);
	void testChestState(const StoryEvent& event, bool opened) const;
	bool testSignHover(const StoryEvent& event);
	bool testApproachStory(const StoryEvent& event);
	void showStory(const std::vector<StoryLine>& lines, const StoryState& state,
		const StoryEvent* interaction = nullptr, const std::string& actorInstance = {});
	const MapManger& world() const noexcept { return maps_; }
	const auto& visitedTiles() const noexcept { return service_.visitedTiles(); }
	Cell landedTile() const { return service_.lastLandedCell(); }
	const auto& visitedWorldMaps() const noexcept { return service_.visitedWorldMaps(); }
	const auto& visitedPaths() const noexcept { return service_.visitedPaths(); }
	const std::string& audioMix() const noexcept { return audioMix_; }
	void setStorySound(std::function<void(const std::string&)> play) { storySound_ = std::move(play); }
	const std::vector<Cell>& approachStops() const noexcept { return approachStops_; }
	bool playingAction() const noexcept { return action_.has_value(); }
	bool blackingOut() const noexcept { return blackoutLeft_ > 0.f; }
	bool showingCard() const noexcept { return card_.has_value(); }
	bool followerOnCue() const noexcept { return returnFollower_.has_value(); }
	bool directedActor(int actor) const { return directed_.contains(actor); }
	void testStorySequence(KeyManager& keys);
	void testPortraitLine(const StoryLine& line, const StoryState& state);
	int selectedOption() const { return option_; }
	bool dialogueOpen() const noexcept { return dialogueOpen_; }
	DialogueDelivery& delivery() { return delivery_; }
	// Hostile instance that touched the player during the last update, if any.
	std::optional<CharacterService::FieldBattleContact> pollBattleContact();
	void defeatHostile(const std::string& instanceId);
	void grantContactGrace(const std::string& instanceId);
	void grantContactGrace(const std::vector<std::string>& instanceIds);

	// Left-click on a walkable tile starts (or replaces) a click-to-move path.
	void onMousePress(sf::Mouse::Button button, sf::Vector2i pixel, sf::Vector2u windowSize);
	// Keep the pointer in screen space so zoom and camera movement can change the target.
	void onMouseMove(sf::Vector2i pixel, sf::Vector2u windowSize);
	bool onMouseWheel(float delta);
	void clearHover();

	// Advance field or dialogue. Does nothing useful while maps are loading except that draw still works.
	void update(float deltaSeconds, KeyManager& keys);
	void draw(sf::RenderTarget& out, const FieldUiStyle& style);
	void drawLoading(sf::RenderTarget& out, const FieldUiStyle& style) const;

private:
	class TilePictures
	{
	public:
		struct Picture
		{
			sf::Texture texture;
			float coverage = 1.f;
		};
		const Picture& get(const MapManger& maps, const std::string& id) const;

	private:
		mutable std::map<std::string, Picture> loaded_;
	};

	static sf::Color toSf(Color color);
	static Cell directionStep(KeyAction action);
	void drawDiamondTile(sf::RenderTarget& out, const std::string& tileId, sf::Vector2f center) const;
	sf::Vector2f drawTerrainCell(sf::RenderTarget& out, Cell cell, const FieldCameraState& camera,
		sf::VertexArray* floorShading);
	void drawActor(sf::RenderTarget& out, const CharacterManager::Actor& actor, float tileX, float tileY,
		const FieldCameraState& camera, bool focused);
	const sf::Texture& objectTexture(const std::filesystem::path& image);
	struct FocusOutline
	{
		sf::Texture texture;
		sf::Vector2f offset;
	};
	// Only the hovered animation needs a CPU copy of its sheet, shared across frames.
	struct ActorFocus
	{
		const sf::Texture* source = nullptr;
		sf::Image pixels;
		std::map<int, FocusOutline> frames;
	};
	static FocusOutline makeFocusOutline(const sf::Image& pixels, sf::IntRect frame, int scale,
		const StoryEvent* event = nullptr);
	static void drawFocus(sf::RenderTarget& out, const sf::Sprite& sprite, const FocusOutline& border);
	bool ensureOcclusionShader();
	void drawObject(sf::RenderTarget& out, const ObjectInstance& instance, const std::filesystem::path& image, const FieldCameraState& camera,
		std::uint8_t alpha, const std::optional<IsoPoint>& playerFoot, const StoryEvent* focus = nullptr);
	void drawObjectDebug(sf::RenderTarget& out, const FieldCameraState& camera) const;
	void updateObjectFade(float deltaSeconds);
	IsoPoint standingPoint(float x, float y) const;
	FieldCameraState currentCamera() const;
	void openDialogue(int speaker);
	void setDialogueSpeaker(const std::string& nameKey);
	void setIllustration(const std::filesystem::path& path);
	bool showingIllustration() const { return !illustrationPath_.empty() && (illustration_ || !worldFallback_); }
	void drawAtmosphere(sf::RenderTarget& out, const FieldCameraState& camera, const Atmosphere& atmosphere) const;
	void drawStoryLight(sf::RenderTarget& out, const FieldCameraState& camera) const;
	void drawFracture(sf::RenderTarget& out, sf::Vector2f origin, float scale) const;
	void drawCard(sf::RenderTarget& out) const;
	void resetShot();
	void showDialogueLine();
	void advanceDialogue();
	void nextStoryLine();
	bool startAction(const StoryAction& step, bool returning = false);
	void updateAction(float seconds);
	void finishAction();
	bool beginActionStep();
	bool actorSlide(int instance, float& x, float& y, float& along) const;
	const CharacterManager::Actor* actionActor(const std::string& name) const;
	std::deque<Cell> walkPath(Cell from, Cell to, int instance) const;
	void drawStory(sf::RenderTarget& out, const FieldUiStyle& style);
	const Animation* disguiseFor(const CharacterManager::Actor& actor) const;
	const CharacterManager::Actor* storyActor(const StoryEvent& event) const;
	sf::Vector2f storyFoot(const StoryEvent& event) const;
	sf::FloatRect signBounds(const StoryEvent& event) const;
	std::optional<sf::FloatRect> storySign(const StoryEvent& event) const;
	sf::FloatRect storyBounds(const StoryEvent& event) const;
	const StoryEvent* hotspotAt(sf::Vector2f point) const;
	bool approachStory(const StoryEvent& event);
	const StoryEvent* storyAt(sf::Vector2f design, std::optional<Cell> cell) const;
	enum class HoverFocus
	{
		Blocked,
		Walkable,
		Interactable,
		Enemy
	};

	struct HoverTarget
	{
		std::optional<Cell> tile;
		sf::Vector2f center{};
		HoverFocus focus = HoverFocus::Blocked;
		const StoryEvent* outline = nullptr;
		const CharacterManager::Actor* actor = nullptr;
	};

	struct ClickFollow
	{
		int actorInstance = -1;
		Cell lastTarget{};
		bool enemy = false;
	};

	void clearClickPath();
	void clearClickFollow();
	void clearClickMove();
	bool onStairs(const StoryEvent& event, IsoPoint world) const;
	bool insideRoom(IsoPoint world) const;
	std::optional<Cell> designToCell(sf::Vector2f point, const FieldCameraState& camera) const;
	std::deque<Cell> findClickPath(Cell from, Cell to) const;
	Cell clickPathStep() const;
	bool hoverInteractableObject(Cell cell) const;
	HoverTarget hoverTarget(const FieldCameraState& camera) const;
	void drawWorld(sf::RenderTarget& out, const FieldCameraState& camera, const HoverTarget& hover, const FieldUiStyle& style);
	void drawHoverTile(sf::RenderTarget& out, const HoverTarget& hover, const FieldUiStyle& style) const;
	static bool actorMouseInteractable(const CharacterManager::Actor& actor) noexcept;
	static bool actorMouseFollowable(const CharacterManager::Actor& actor) noexcept;
	const CharacterManager::Actor* followableActorAt(sf::Vector2f point, std::optional<Cell> cell) const;
	std::optional<Cell> bestApproachCell(Cell from, Cell target) const;
	void refreshFollowPath();
	bool tryStartFollowInteraction();
	std::optional<Cell> followBumpStep() const;

	MapManger& maps_;
	ObjectManager& objects_;
	CharacterManager& characters_;
	CharacterService& service_;
	DialogueManager& dialogues_;
	Camera& camera_;
	sf::Font& dialogueFont_;

	std::deque<Cell> clickPath_;
	std::optional<ClickFollow> clickFollow_;
	std::optional<sf::Vector2f> pointer_;
	struct Interior
	{
		std::string backdrop;
		int backdropIndex;
		IsoRect bounds;
		IsoRect artwork; // Local bounds excluding transparent padding.
		sf::Image pixels;
		IsoRect cameraBounds() const;
		bool contains(IsoPoint point) const;
	};
	std::optional<Interior> interior_;
	bool doorFadeOut_ = false;
	float doorOpacity_ = 0.f;
	std::string revealedActor_;
	// After a map transition, ignore still-held move keys until they are all released
	// so the player remains on the entry boundary instead of walking off it immediately.
	bool ignoreHeldMove_ = false;
	bool dialogueOpen_ = false;
	std::string dialogueLine_;
	DialogueDelivery delivery_;
	std::string dialogueEffect_;
	std::string audioMix_;
	std::filesystem::path illustrationPath_;
	std::optional<sf::Texture> illustration_;
	std::string dialogueActor_;
	float blackoutLeft_ = 0.f;
	std::string dialogueSpeakerKey_;
	sf::String dialogueName_;
	sf::String dialogueWrapped_;
	unsigned dialogueWrappedSize_ = 0;
	float dialogueBobSeconds_ = 0.f;
	bool dialogueLastLine_ = false;
	int dialogueSpeaker_ = -1;
	std::vector<const StoryEvent*> markers_;
	std::set<std::string> openedChests_;
	struct OpeningPlayback
	{
		float frame = 0.f;
		int fps = 0;
		int count = 0;
	};
	std::map<std::string, OpeningPlayback> openings_;
	std::vector<const StoryEvent*> floorFeatures_;
	sf::Color sceneTint_ = sf::Color::Transparent;
	Atmosphere mapAtmosphere_;
	std::optional<Atmosphere> eventAtmosphere_, deferredAtmosphere_;
	double atmosphereSeconds_ = 0.0;
	bool worldFallback_ = false;
	std::optional<FieldCameraState> shotCamera_;
	StoryColor screenColor_{};
	std::optional<StoryCard> card_;
	const StoryEvent* approaching_ = nullptr;
	const StoryEvent* landingDoor_ = nullptr;
	std::deque<StoryLine> storyLines_;
	struct IncomingActor
	{
		std::string id;
		int instance = -1;
		std::deque<Cell> path;
		std::size_t segment = 0;
		float progress = 0.f;
	};
	struct PlayingAction
	{
		StoryAction step;
		int actor = -1;
		float elapsed = 0.f;
		Cell from{};
		FieldCameraState start;
		std::optional<FieldCameraState> end;
		float startZoom = 1.f;
		StoryColor fromColor{};
		std::deque<Cell> path;
		std::vector<IncomingActor> incoming;
		// The helper starts after the main clip finishes. Neither actor leaves their tile.
		int helper = -1;
		float helperStart = 0.f, helperLift = 0.f, helperAlert = 0.f, helperProgress = 0.f;
	};
	bool beginApproach(PlayingAction& play);
	void advanceApproach(PlayingAction& play);
	bool beginVisual(PlayingAction& play);
	void advanceVisual(const PlayingAction& play);
	std::vector<Cell> approachStops_;
	std::optional<PlayingAction> action_;
	std::optional<StoryAction> returnFollower_;
	std::set<int> directed_;
	std::function<void(const std::string&)> storySound_;
	std::array<std::string, 2> options_;
	std::array<sf::FloatRect, 2> optionRects_;
	int option_ = -1;
	FieldViewTransform view_;
	std::vector<float> zoomPresets_{ 1.f };
	TilePictures pictures_;
	std::optional<sf::Texture> cliffStrip_;
	struct SpriteSheet
	{
		sf::Texture texture;
		std::vector<EquipmentLayer> layers;
	};
	std::map<std::string, SpriteSheet> sprites_;
	std::map<std::string, sf::Texture> objectTextures_;
	std::map<std::string, FocusOutline> focusOutlines_;
	ActorFocus actorFocus_;
	std::optional<sf::Shader> occlusionShader_;
	bool occlusionShaderFailed_ = false;
	std::uint8_t occlusionAlpha_ = 160;
	float occlusionFadeSpeed_ = 8.f;
	std::unordered_map<std::string, ObjectRenderState> objectRenderStates_;
	bool showFollowers_ = true;
	ShadowSettings shadowSettings_;
	std::optional<ObjectShadows> shadows_;
	bool debugTools_ = false;
	bool objectDebug_ = false;
	int fadeChapter_ = -1;
	int fadeMapX_ = -1;
	int fadeMapY_ = -1;
};
}
