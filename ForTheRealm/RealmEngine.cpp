#include "framework.h"
#include "ForTheRealm.h"
#include <windowsx.h>
#include <commdlg.h>
#include <array>
#include <cmath>
#include <map>
#include <cstdint>
#include <limits>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <vector>
#include <string>

#pragma comment(lib, "Comdlg32.lib")

namespace
{
	constexpr int MainMapWidth = 22;
	constexpr int MainMapHeight = 14;
	constexpr int StudioMapWidth = 22;
	constexpr int StudioMapHeight = 14;
	constexpr COLORREF Background = RGB(19, 25, 34);
	constexpr COLORREF Panel = RGB(29, 38, 50);
	constexpr COLORREF PanelLight = RGB(39, 50, 64);
	constexpr COLORREF Gold = RGB(235, 190, 96);
	constexpr COLORREF Text = RGB(232, 230, 219);
	constexpr COLORREF Muted = RGB(157, 169, 178);
	constexpr COLORREF Green = RGB(86, 139, 91);
	constexpr COLORREF Water = RGB(53, 105, 139);
	constexpr COLORREF Stone = RGB(93, 98, 102);
	constexpr COLORREF Forest = RGB(48, 91, 62);
	constexpr COLORREF Creature = RGB(169, 75, 66);
	constexpr COLORREF Item = RGB(209, 166, 69);

	enum class Screen { Play, Character, Inventory, Quests };
	enum class Brush { Grass, Water, Wall, Forest, Creature, Item, Trigger };
enum class TriggerType { LoadZone = 0, Encounter = 1, CustomEvent = 2, Quest = 3, Script = 4 };
enum class ItemKind { Weapon, Armor, Consumable, OffHand };

struct QuestState
{
    std::wstring id;
    std::wstring title;
    std::wstring description;
    std::wstring objective;
    int progress = 0;
    int required = 1;
    bool complete = false;
};

struct InventoryStack
{
    int itemId;
    int quantity;
};

struct ActorStats
{
    int health = 100;
    int maxHealth = 100;
    int mana = 100;
    int maxMana = 100;
};

struct NpcState
{
    std::wstring name = L"Forest Sprite";
    ActorStats stats{ 40, 40, 20, 20 };
};

struct ItemDefinition
{
    const wchar_t* name;
    const wchar_t* description;
    ItemKind kind;
};

struct TriggerData
{
    TriggerType type = TriggerType::LoadZone;
    std::wstring target = L"Greenhollow.zone.csv";
};

	Screen currentScreen = Screen::Play;
	Brush activeBrush = Brush::Grass;
    TriggerType activeTriggerType = TriggerType::LoadZone;
	HWND studioWindow = nullptr;
    HWND triggerTargetEdit = nullptr;
    bool updatingTriggerEdit = false;
	int playerX = 7;
	int playerY = 6;
	int characterClass = 0;
	int characterAppearance = 0;
	int characterRace = 0;
	int selectedItem = 0;
    int selectedQuest = 0;
    int scriptDepth = 0;
    std::vector<QuestState> quests;
    std::map<std::wstring, std::wstring> gameFlags;
    std::vector<InventoryStack> inventory = { { 0, 1 }, { 1, 1 }, { 2, 2 }, { 3, 1 } };
	int equippedWeapon = 0;
	int equippedArmor = 1;
	int equippedOffHand = 3;
	ActorStats playerStats{ 72, 100, 48, 100 };
	NpcState npcStates[MainMapHeight][MainMapWidth]{};
	int gold = 2;
	int silver = 14;
	int copper = 36;
	int map[MainMapHeight][MainMapWidth]{};
	int studioMap[StudioMapHeight][StudioMapWidth]{};
    TriggerData mainTriggers[MainMapHeight][MainMapWidth]{};
    TriggerData studioTriggers[StudioMapHeight][StudioMapWidth]{};
    int selectedTriggerX = -1;
    int selectedTriggerY = -1;
    int activeMapWidth = MainMapWidth;
    int activeMapHeight = MainMapHeight;
    std::wstring activeZoneName = L"Greenhollow";
	std::wstring characterName = L"Aerin";
	bool mapInitialized = false;

	const wchar_t* ClassNames[] = { L"Warden", L"Arcanist", L"Ranger", L"Vanguard" };
	const wchar_t* RaceNames[] = { L"Human", L"Elf", L"Dwarf", L"Halfling" };
	const ItemDefinition ItemDefinitions[] = {
        { L"Oakwood sword", L"Weapon / Dependable starter blade", ItemKind::Weapon },
        { L"Traveler's coat", L"Armor / Worn leather, well-traveled", ItemKind::Armor },
        { L"Redberry tonic", L"Consumable / Restores 25 health", ItemKind::Consumable },
        { L"Iron buckler", L"Off-hand / Small iron shield", ItemKind::OffHand }
    };
    constexpr int ItemDefinitionCount = static_cast<int>(sizeof(ItemDefinitions) / sizeof(ItemDefinitions[0]));
	const wchar_t* BrushNames[] = { L"Grass", L"Water", L"Stone wall", L"Forest", L"Creature", L"Item", L"Trigger" };
    const wchar_t* TriggerTypeNames[] = { L"Load zone", L"Encounter", L"Custom event", L"Start quest", L"Run JSON scene" };

	void Fill(HDC dc, int x, int y, int width, int height, COLORREF color)
	{
		HBRUSH brush = CreateSolidBrush(color);
		RECT rect{ x, y, x + width, y + height };
		FillRect(dc, &rect, brush);
		DeleteObject(brush);
	}

	void DrawTextAt(HDC dc, int x, int y, const std::wstring& value, COLORREF color = Text, int size = 16, bool bold = false)
	{
		SetTextColor(dc, color);
		SetBkMode(dc, TRANSPARENT);
		HFONT font = CreateFontW(size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
			DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
		HFONT oldFont = static_cast<HFONT>(SelectObject(dc, font));
		TextOutW(dc, x, y, value.c_str(), static_cast<int>(value.size()));
		SelectObject(dc, oldFont);
		DeleteObject(font);
	}

	void Button(HDC dc, int x, int y, int width, int height, const wchar_t* label, bool selected = false)
	{
		Fill(dc, x, y, width, height, selected ? RGB(106, 79, 45) : PanelLight);
		DrawTextAt(dc, x + 12, y + 8, label, selected ? Gold : Text, 14, true);
	}

	void InitializeMaps()
	{
		if (mapInitialized) return;
		for (int y = 0; y < MainMapHeight; ++y)
			for (int x = 0; x < MainMapWidth; ++x)
				map[y][x] = (x == 0 || y == 0 || x == MainMapWidth - 1 || y == MainMapHeight - 1) ? 2 : 0;
		for (int x = 3; x < 8; ++x) map[3][x] = 3;
		map[7][11] = 1; map[8][11] = 1; map[8][12] = 1;
		map[5][4] = 4; map[9][9] = 5;
        map[6][14] = 6;
        map[6][12] = 6; mainTriggers[6][12].type = TriggerType::Encounter; mainTriggers[6][12].target = L"Forest Sprite";
        map[8][13] = 6; mainTriggers[8][13].type = TriggerType::CustomEvent; mainTriggers[8][13].target = L"quest.demo";
		mapInitialized = true;
	}

		TriggerData MakeTriggerData(TriggerType type)
	{
		TriggerData data;
		data.type = type;
		if (type == TriggerType::Encounter) data.target = L"Forest Sprite";
		else if (type == TriggerType::CustomEvent) data.target = L"quest.demo";
		else if (type == TriggerType::Quest) data.target = L"quest.new";
		else if (type == TriggerType::Script) data.target = L"Scenes\\ExampleQuest.json";
		else data.target = L"Greenhollow.zone.csv";
		return data;
	}

	bool ParseInteger(const std::wstring& text, int& value)
	{
		std::wistringstream stream(text);
		stream >> value;
		if (!stream) return false;
        stream >> std::ws;
        return stream.eof();
	}

	std::vector<std::wstring> ParseCsvRow(const std::wstring& line)
	{
		std::vector<std::wstring> fields;
		std::wstring field;
		bool quoted = false;
		for (size_t i = 0; i < line.size(); ++i)
		{
			if (line[i] == L'"')
			{
				if (quoted && i + 1 < line.size() && line[i + 1] == L'"') { field.push_back(L'"'); ++i; }
				else quoted = !quoted;
			}
			else if (line[i] == L',' && !quoted) { fields.push_back(field); field.clear(); }
			else field.push_back(line[i]);
		}
		fields.push_back(field);
		return fields;
	}

	std::wstring EscapeCsvField(const std::wstring& value)
	{
		std::wstring escaped = L"\"";
		for (wchar_t ch : value)
		{
			if (ch == L'"') escaped += L"\"\"";
			else escaped.push_back(ch);
		}
		escaped.push_back(L'"');
		return escaped;
	}

		enum class JsonKind { Null, Boolean, Number, String, Array, Object };

	struct JsonValue
	{
		JsonKind kind = JsonKind::Null;
		bool boolean = false;
		double number = 0;
		std::wstring string;
		std::vector<JsonValue> array;
		std::map<std::wstring, JsonValue> object;
	};

	class JsonParser
	{
	public:
		explicit JsonParser(const std::wstring& source) : source_(source) {}
		bool Parse(JsonValue& value, std::wstring& error)
		{
			if (!ParseValue(value, 0)) { error = error_; return false; }
			SkipWhitespace();
			if (position_ != source_.size()) { error = L"Unexpected characters after JSON document."; return false; }
			return true;
		}
	private:
		const std::wstring& source_;
		size_t position_ = 0;
		std::wstring error_;
		void SkipWhitespace()
		{
			while (position_ < source_.size() && (source_[position_] == L' ' || source_[position_] == L'\t' || source_[position_] == L'\r' || source_[position_] == L'\n')) ++position_;
		}
		bool ParseString(std::wstring& value)
		{
			if (position_ >= source_.size() || source_[position_++] != L'"') return false;
			while (position_ < source_.size())
			{
				wchar_t ch = source_[position_++];
				if (ch == L'"') return true;
				if (ch < 0x20) { error_ = L"Unescaped control character in JSON string."; return false; }
				if (ch != L'\\') { value.push_back(ch); continue; }
				if (position_ >= source_.size()) break;
				ch = source_[position_++];
				switch (ch)
				{
				case L'"': case L'\\': case L'/': value.push_back(ch); break;
				case L'b': value.push_back(L'\b'); break;
				case L'f': value.push_back(L'\f'); break;
				case L'n': value.push_back(L'\n'); break;
				case L'r': value.push_back(L'\r'); break;
				case L't': value.push_back(L'\t'); break;
				case L'u':
				{
					if (position_ + 4 > source_.size()) { error_ = L"Incomplete JSON Unicode escape."; return false; }
					unsigned int code = 0;
					for (int i = 0; i < 4; ++i)
					{
						const wchar_t digit = source_[position_++];
						code <<= 4;
						if (digit >= L'0' && digit <= L'9') code |= digit - L'0';
						else if (digit >= L'a' && digit <= L'f') code |= digit - L'a' + 10;
						else if (digit >= L'A' && digit <= L'F') code |= digit - L'A' + 10;
						else { error_ = L"Invalid JSON Unicode escape."; return false; }
					}
					value.push_back(static_cast<wchar_t>(code));
					break;
				}
				default: error_ = L"Invalid JSON string escape."; return false;
				}
			}
			error_ = L"Unterminated JSON string.";
			return false;
		}
		bool ParseValue(JsonValue& value, int depth)
		{
			if (depth > 32) { error_ = L"JSON nesting exceeds the supported depth of 32."; return false; }
			SkipWhitespace();
			if (position_ >= source_.size()) { error_ = L"Unexpected end of JSON document."; return false; }
			const wchar_t ch = source_[position_];
			if (ch == L'"') { value.kind = JsonKind::String; return ParseString(value.string); }
			if (ch == L'{')
			{
				++position_; value.kind = JsonKind::Object; SkipWhitespace();
				if (position_ < source_.size() && source_[position_] == L'}') { ++position_; return true; }
				while (position_ < source_.size())
				{
					SkipWhitespace(); std::wstring key;
					if (!ParseString(key)) { if (error_.empty()) error_ = L"Expected a JSON object key."; return false; }
					SkipWhitespace();
					if (position_ >= source_.size() || source_[position_++] != L':') { error_ = L"Expected ':' after JSON object key."; return false; }
					JsonValue child;
					if (!ParseValue(child, depth + 1)) return false;
					if (!value.object.emplace(key, std::move(child)).second) { error_ = L"Duplicate key in JSON object."; return false; }
					SkipWhitespace();
					if (position_ < source_.size() && source_[position_] == L'}') { ++position_; return true; }
					if (position_ >= source_.size() || source_[position_++] != L',') { error_ = L"Expected ',' or '}' in JSON object."; return false; }
				}
				error_ = L"Unterminated JSON object."; return false;
			}
			if (ch == L'[')
			{
				++position_; value.kind = JsonKind::Array; SkipWhitespace();
				if (position_ < source_.size() && source_[position_] == L']') { ++position_; return true; }
				while (position_ < source_.size())
				{
					JsonValue child;
					if (!ParseValue(child, depth + 1)) return false;
					value.array.push_back(std::move(child)); SkipWhitespace();
					if (position_ < source_.size() && source_[position_] == L']') { ++position_; return true; }
					if (position_ >= source_.size() || source_[position_++] != L',') { error_ = L"Expected ',' or ']' in JSON array."; return false; }
				}
				error_ = L"Unterminated JSON array."; return false;
			}
			if (source_.compare(position_, 4, L"true") == 0) { position_ += 4; value.kind = JsonKind::Boolean; value.boolean = true; return true; }
			if (source_.compare(position_, 5, L"false") == 0) { position_ += 5; value.kind = JsonKind::Boolean; value.boolean = false; return true; }
			if (source_.compare(position_, 4, L"null") == 0) { position_ += 4; return true; }
			const size_t numberStart = position_;
			if (source_[position_] == L'-') ++position_;
			if (position_ < source_.size() && source_[position_] == L'0') ++position_;
			else
			{
				const size_t digitStart = position_;
				while (position_ < source_.size() && source_[position_] >= L'0' && source_[position_] <= L'9') ++position_;
				if (digitStart == position_) { error_ = L"Invalid JSON value."; return false; }
			}
			if (position_ < source_.size() && source_[position_] == L'.')
			{
				++position_; const size_t fractionStart = position_;
				while (position_ < source_.size() && source_[position_] >= L'0' && source_[position_] <= L'9') ++position_;
				if (fractionStart == position_) { error_ = L"Invalid JSON number fraction."; return false; }
			}
			if (position_ < source_.size() && (source_[position_] == L'e' || source_[position_] == L'E'))
			{
				++position_; if (position_ < source_.size() && (source_[position_] == L'+' || source_[position_] == L'-')) ++position_;
				const size_t exponentStart = position_;
				while (position_ < source_.size() && source_[position_] >= L'0' && source_[position_] <= L'9') ++position_;
				if (exponentStart == position_) { error_ = L"Invalid JSON number exponent."; return false; }
			}
			try { value.number = std::stod(source_.substr(numberStart, position_ - numberStart)); }
			catch (const std::exception&) { error_ = L"JSON number is outside the supported range."; return false; }
			if (!std::isfinite(value.number)) { error_ = L"JSON number must be finite."; return false; }
			value.kind = JsonKind::Number;
			return true;
		}
	};

	const JsonValue* JsonProperty(const JsonValue& object, const wchar_t* name)
	{
		if (object.kind != JsonKind::Object) return nullptr;
		const auto found = object.object.find(name);
		return found == object.object.end() ? nullptr : &found->second;
	}

	bool JsonInteger(const JsonValue* value, int& result)
	{
		if (!value || value->kind != JsonKind::Number || std::floor(value->number) != value->number ||
			value->number < (std::numeric_limits<int>::min)() || value->number > (std::numeric_limits<int>::max)()) return false;
		result = static_cast<int>(value->number);
		return true;
	}
		int FindQuest(const std::wstring& id)
	{
		for (int i = 0; i < static_cast<int>(quests.size()); ++i)
			if (quests[i].id == id) return i;
		return -1;
	}

	void StartQuest(const std::wstring& id, const std::wstring& title, const std::wstring& description,
		const std::wstring& objective, int required)
	{
		const int existing = FindQuest(id);
		if (existing >= 0)
		{
			if (quests[existing].complete) quests[existing].complete = false;
			quests[existing].title = title;
			quests[existing].description = description;
			quests[existing].objective = objective;
			quests[existing].required = required;
			if (quests[existing].progress >= required) quests[existing].progress = 0;
			selectedQuest = existing;
			return;
		}
		quests.push_back({ id, title, description, objective, 0, required, false });
		selectedQuest = static_cast<int>(quests.size()) - 1;
	}

	bool GetRequiredString(const JsonValue& object, const wchar_t* name, std::wstring& result, std::wstring& error)
	{
		const JsonValue* property = JsonProperty(object, name);
		if (!property || property->kind != JsonKind::String || property->string.empty())
		{
			error = std::wstring(L"Action requires a non-empty string property '") + name + L"'.";
			return false;
		}
		result = property->string;
		return true;
	}

	bool GetOptionalInteger(const JsonValue& object, const wchar_t* name, int defaultValue, int& result, std::wstring& error)
	{
		const JsonValue* property = JsonProperty(object, name);
		if (!property) { result = defaultValue; return true; }
		if (!JsonInteger(property, result))
		{
			error = std::wstring(L"Action property '") + name + L"' must be an integer.";
			return false;
		}
		return true;
	}

	int FindItemId(const std::wstring& name)
	{
		for (int i = 0; i < ItemDefinitionCount; ++i)
			if (name == ItemDefinitions[i].name) return i;
		return -1;
	}

	enum class SceneActionType { Dialogue, Move, GiveItem, GiveCurrency, Heal, SetFlag, QuestStart, QuestProgress, QuestComplete, LoadZone, SetTile };

	struct SceneAction
	{
		SceneActionType type = SceneActionType::Dialogue;
		std::wstring text;
		std::wstring id;
		std::wstring title;
		std::wstring description;
		std::wstring objective;
		std::wstring value;
		int x = 0, y = 0, amount = 0, itemId = -1, gold = 0, silver = 0, copper = 0, health = 0, mana = 0, tile = 0;
	};

	bool CompileSceneActions(const JsonValue& document, std::vector<SceneAction>& actions, std::wstring& error)
	{
		if (document.kind != JsonKind::Object) { error = L"Scene script root must be a JSON object."; return false; }
		const JsonValue* version = JsonProperty(document, L"version");
		int versionNumber = 1;
		if (version && (!JsonInteger(version, versionNumber) || versionNumber != 1))
			{ error = L"Only scene script version 1 is supported."; return false; }
		std::wstring sceneName;
		if (!GetRequiredString(document, L"scene", sceneName, error)) return false;
		const JsonValue* actionArray = JsonProperty(document, L"actions");
		if (!actionArray || actionArray->kind != JsonKind::Array || actionArray->array.size() > 256)
			{ error = L"Scene must contain an actions array with no more than 256 actions."; return false; }
		for (const JsonValue& source : actionArray->array)
		{
			if (source.kind != JsonKind::Object) { error = L"Every scene action must be a JSON object."; return false; }
			std::wstring type;
			if (!GetRequiredString(source, L"type", type, error)) return false;
			SceneAction action;
			if (type == L"dialogue")
			{
				action.type = SceneActionType::Dialogue;
				if (!GetRequiredString(source, L"text", action.text, error)) return false;
				const JsonValue* title = JsonProperty(source, L"title");
				if (title && title->kind != JsonKind::String) { error = L"Dialogue title must be a string."; return false; }
				if (title) action.title = title->string;
			}
			else if (type == L"move")
			{
				action.type = SceneActionType::Move;
				if (!GetOptionalInteger(source, L"x", -1, action.x, error) || !GetOptionalInteger(source, L"y", -1, action.y, error) ||
					action.x < 0 || action.x >= MainMapWidth || action.y < 0 || action.y >= MainMapHeight)
					{ if (error.empty()) error = L"Move action coordinates are outside the map."; return false; }
			}
			else if (type == L"giveItem")
			{
				action.type = SceneActionType::GiveItem;
				const JsonValue* item = JsonProperty(source, L"item");
				if (item && item->kind == JsonKind::String) action.itemId = FindItemId(item->string);
				else if (item && item->kind == JsonKind::Number && std::floor(item->number) == item->number && item->number >= 0 && item->number < ItemDefinitionCount) action.itemId = static_cast<int>(item->number);
				if (action.itemId < 0 || !GetOptionalInteger(source, L"quantity", 1, action.amount, error) || action.amount <= 0 || action.amount > 10000)
					{ if (error.empty()) error = L"giveItem requires a known item and quantity from 1 to 10000."; return false; }
			}
			else if (type == L"giveCurrency")
			{
				action.type = SceneActionType::GiveCurrency;
				if (!GetOptionalInteger(source, L"gold", 0, action.gold, error) || !GetOptionalInteger(source, L"silver", 0, action.silver, error) ||
					!GetOptionalInteger(source, L"copper", 0, action.copper, error) || action.gold < 0 || action.silver < 0 || action.copper < 0)
					{ if (error.empty()) error = L"Currency amounts must be non-negative integers."; return false; }
			}
			else if (type == L"heal")
			{
				action.type = SceneActionType::Heal;
				if (!GetOptionalInteger(source, L"health", 0, action.health, error)) return false;
				const JsonValue* mana = JsonProperty(source, L"mana");
				const JsonValue* legacyFocus = JsonProperty(source, L"focus");
				if (mana && legacyFocus) { error = L"heal may specify 'mana' or legacy 'focus', but not both."; return false; }
				if (!GetOptionalInteger(source, mana ? L"mana" : L"focus", 0, action.mana, error) || action.health < 0 || action.mana < 0)
					{ if (error.empty()) error = L"heal values must be non-negative integers."; return false; }
			}
			else if (type == L"setFlag")
			{
				action.type = SceneActionType::SetFlag;
				if (!GetRequiredString(source, L"id", action.id, error)) return false;
				const JsonValue* value = JsonProperty(source, L"value");
				if (!value || (value->kind != JsonKind::String && value->kind != JsonKind::Boolean && value->kind != JsonKind::Number))
					{ error = L"setFlag value must be a string, number, or boolean."; return false; }
				if (value->kind == JsonKind::String) action.value = value->string;
				else if (value->kind == JsonKind::Boolean) action.value = value->boolean ? L"true" : L"false";
				else action.value = std::to_wstring(value->number);
			}
			else if (type == L"questStart")
			{
				action.type = SceneActionType::QuestStart;
				if (!GetRequiredString(source, L"id", action.id, error) || !GetRequiredString(source, L"title", action.title, error) ||
					!GetRequiredString(source, L"objective", action.objective, error)) return false;
				const JsonValue* description = JsonProperty(source, L"description");
				if (description && description->kind != JsonKind::String) { error = L"Quest description must be a string."; return false; }
				if (description) action.description = description->string;
				if (!GetOptionalInteger(source, L"required", 1, action.amount, error) || action.amount <= 0 || action.amount > 100000)
					{ if (error.empty()) error = L"Quest required count must be between 1 and 100000."; return false; }
			}
			else if (type == L"questProgress" || type == L"questComplete")
			{
				action.type = type == L"questProgress" ? SceneActionType::QuestProgress : SceneActionType::QuestComplete;
				if (!GetRequiredString(source, L"id", action.id, error)) return false;
				if (action.type == SceneActionType::QuestProgress && (!GetOptionalInteger(source, L"amount", 1, action.amount, error) || action.amount <= 0 || action.amount > 100000))
					{ if (error.empty()) error = L"Quest progress amount must be positive."; return false; }
			}
			else if (type == L"loadZone")
			{
				action.type = SceneActionType::LoadZone;
				if (!GetRequiredString(source, L"file", action.text, error)) return false;
			}
			else if (type == L"setTile")
			{
				action.type = SceneActionType::SetTile;
				if (!GetOptionalInteger(source, L"x", -1, action.x, error) || !GetOptionalInteger(source, L"y", -1, action.y, error) ||
					!GetOptionalInteger(source, L"tile", -1, action.tile, error) || action.x < 0 || action.x >= MainMapWidth || action.y < 0 || action.y >= MainMapHeight || action.tile < 0 || action.tile > 6)
					{ if (error.empty()) error = L"setTile requires valid map coordinates and a tile type from 0 to 6."; return false; }
			}
			else { error = L"Unsupported scene action type: " + type; return false; }
			actions.push_back(std::move(action));
		}
		return true;
	}

	std::filesystem::path ResolveContentPath(const std::wstring& filename)
	{
		const std::filesystem::path requested(filename);
		if (requested.is_absolute()) return requested;
		wchar_t executable[MAX_PATH]{};
		const DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
		if (length == 0 || length >= MAX_PATH) return requested;
		return std::filesystem::path(executable).parent_path() / requested;
	}

	bool LoadSceneDocument(const std::wstring& filename, JsonValue& document, std::wstring& error)
	{
		const std::filesystem::path path = ResolveContentPath(filename);
		std::error_code fileError;
		const uintmax_t size = std::filesystem::file_size(path, fileError);
		if (fileError) { error = L"Could not inspect the scene file: " + path.wstring(); return false; }
		if (size > 1024 * 1024) { error = L"Scene scripts are limited to 1 MiB."; return false; }
		std::ifstream file(path, std::ios::binary);
		if (!file) { error = L"Could not open scene script: " + path.wstring(); return false; }
		std::string bytes(static_cast<size_t>(size), '\0');
		if (size > 0) file.read(bytes.data(), static_cast<std::streamsize>(size));
		if (!file && !file.eof()) { error = L"Could not read the complete scene script."; return false; }
		if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF && static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF) bytes.erase(0, 3);
		if (bytes.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) { error = L"Scene script is too large to decode."; return false; }
		const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
		if (required == 0 && !bytes.empty()) { error = L"Scene script must be valid UTF-8 JSON."; return false; }
		std::wstring source(static_cast<size_t>(required), L'\0');
		if (required > 0 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), source.data(), required) != required)
			{ error = L"Could not decode scene script as UTF-8."; return false; }
		JsonParser parser(source);
		return parser.Parse(document, error);
	}

	void ProcessEnteredTile(HWND hwnd, int x, int y);
	void ResolveNpcEncounter(HWND hwnd, int x, int y);
	bool RunSceneScript(HWND hwnd, const std::wstring& filename, std::wstring& error);
	bool LoadZoneFile(const std::wstring& filename, std::wstring& error)
	{
		std::wifstream file{ ResolveContentPath(filename) };
		if (!file) { error = L"Could not open the target zone file."; return false; }
		std::wstring line;
		if (!std::getline(file, line) || (line != L"ForTheRealm Zone,1" && line != L"ForTheRealm Zone,2" && line != L"ForTheRealm Zone,3"))
			{ error = L"This is not a supported ForTheRealm zone file."; return false; }
		const bool hasTriggerSection = line != L"ForTheRealm Zone,1";
		const int maxTriggerType = line == L"ForTheRealm Zone,3" ? 4 : 2;

		std::vector<std::wstring> fields;
		int width = 0, height = 0;
		if (!std::getline(file, line)) { error = L"Zone name is missing."; return false; }
		fields = ParseCsvRow(line);
		if (fields.size() != 2 || fields[0] != L"Name") { error = L"Zone name metadata is invalid."; return false; }
		const std::wstring name = fields[1];
		if (!std::getline(file, line)) { error = L"Zone width is missing."; return false; }
		fields = ParseCsvRow(line);
		if (fields.size() != 2 || fields[0] != L"Width" || !ParseInteger(fields[1], width) || width < 3 || width > MainMapWidth)
			{ error = L"Zone width must be between 3 and 22 tiles."; return false; }
		if (!std::getline(file, line)) { error = L"Zone height is missing."; return false; }
		fields = ParseCsvRow(line);
		if (fields.size() != 2 || fields[0] != L"Height" || !ParseInteger(fields[1], height) || height < 3 || height > MainMapHeight)
			{ error = L"Zone height must be between 3 and 14 tiles."; return false; }
		if (!std::getline(file, line) || line != L"Tiles") { error = L"Zone tile data is missing."; return false; }

		int newMap[MainMapHeight][MainMapWidth]{};
		bool triggerSeen[MainMapHeight][MainMapWidth]{};
		TriggerData newTriggers[MainMapHeight][MainMapWidth]{};
		for (int y = 0; y < height; ++y)
		{
			if (!std::getline(file, line)) { error = L"Zone tile rows are incomplete."; return false; }
			fields = ParseCsvRow(line);
			if (fields.size() != static_cast<size_t>(width)) { error = L"A zone tile row has an invalid number of columns."; return false; }
			for (int x = 0; x < width; ++x)
				if (!ParseInteger(fields[x], newMap[y][x]) || newMap[y][x] < 0 || newMap[y][x] > 6)
					{ error = L"Zone tile data contains an invalid tile type."; return false; }
		}
		if (hasTriggerSection && (!std::getline(file, line) || line != L"Triggers")) { error = L"Zone trigger metadata is missing."; return false; }
		while (hasTriggerSection && std::getline(file, line))
		{
			if (line.empty()) continue;
			fields = ParseCsvRow(line);
			int x = 0, y = 0, type = 0;
			if (fields.size() != 4 || !ParseInteger(fields[0], x) || !ParseInteger(fields[1], y) ||
				!ParseInteger(fields[2], type) || x < 0 || x >= width || y < 0 || y >= height || type < 0 || type > maxTriggerType || newMap[y][x] != 6 || fields[3].empty() || triggerSeen[y][x])
				{ error = L"Zone contains invalid trigger metadata."; return false; }
			newTriggers[y][x].type = static_cast<TriggerType>(type);
			newTriggers[y][x].target = fields[3];
			triggerSeen[y][x] = true;
		}
		if (file.bad()) { error = L"A read error occurred while loading the zone."; return false; }
		int spawnX = -1, spawnY = -1;
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
			{
				if ((newMap[y][x] == 6) != triggerSeen[y][x]) { error = L"Each trigger tile must have exactly one trigger definition."; return false; }
				if (spawnX < 0 && newMap[y][x] == 0) { spawnX = x; spawnY = y; }
			}
		if (spawnX < 0) { error = L"Zone has no open grass tile for the player spawn."; return false; }

		for (int y = 0; y < MainMapHeight; ++y)
			for (int x = 0; x < MainMapWidth; ++x)
			{
				map[y][x] = x < width && y < height ? newMap[y][x] : 2;
				mainTriggers[y][x] = newTriggers[y][x];
				npcStates[y][x] = NpcState{};
			}
		activeMapWidth = width;
		activeMapHeight = height;
		activeZoneName = name;
		playerX = spawnX;
		playerY = spawnY;
		return true;
	}

		void RunTrigger(HWND hwnd, int x, int y)
	{
		const TriggerData trigger = mainTriggers[y][x];
		switch (trigger.type)
		{
		case TriggerType::LoadZone:
		{
			std::wstring error;
			if (!LoadZoneFile(trigger.target, error))
				MessageBoxW(hwnd, error.c_str(), L"Zone transition failed", MB_OK | MB_ICONERROR);
			else
			{
				InvalidateRect(hwnd, nullptr, FALSE);
				const std::wstring message = L"Entered " + activeZoneName + L".";
				MessageBoxW(hwnd, message.c_str(), L"Zone transition", MB_OK | MB_ICONINFORMATION);
			}
			break;
		}
		case TriggerType::Encounter:
		{
			const std::wstring message = L"Encounter triggered: " + trigger.target;
			MessageBoxW(hwnd, message.c_str(), L"Encounter", MB_OK | MB_ICONINFORMATION);
			break;
		}
		case TriggerType::Quest:
			StartQuest(trigger.target, trigger.target, L"Started by a zone trigger.", L"Complete the objective.", 1);
			MessageBoxW(hwnd, trigger.target.c_str(), L"Quest started", MB_OK | MB_ICONINFORMATION);
			break;
		case TriggerType::Script:
		{
			std::wstring error;
			if (!RunSceneScript(hwnd, trigger.target, error))
			{
				const std::wstring message = L"Could not run scene script '" + trigger.target + L"':\n" + error;
				MessageBoxW(hwnd, message.c_str(), L"Scene script failed", MB_OK | MB_ICONERROR);
			}
			break;
		}
		case TriggerType::CustomEvent:
		{
			const std::wstring message = L"Custom event: " + trigger.target + L"\nNo handler is registered for this event ID.";
			MessageBoxW(hwnd, message.c_str(), L"Custom event", MB_OK | MB_ICONINFORMATION);
			break;
		}
		}
	}
	int InventoryQuantity(int itemId)
	{
		for (const InventoryStack& stack : inventory)
			if (stack.itemId == itemId) return stack.quantity;
		return 0;
	}

	void AddInventoryItem(int itemId, int quantity)
	{
		if (itemId < 0 || itemId >= ItemDefinitionCount || quantity <= 0) return;
		for (InventoryStack& stack : inventory)
			if (stack.itemId == itemId)
			{
				stack.quantity += quantity;
				return;
			}
		inventory.push_back({ itemId, quantity });
	}

	bool IsEquipped(int itemId)
	{
		return equippedWeapon == itemId || equippedArmor == itemId || equippedOffHand == itemId;
	}

	void UseOrEquipSelectedItem(HWND hwnd)
	{
		if (selectedItem < 0 || selectedItem >= static_cast<int>(inventory.size())) return;
		const InventoryStack& stack = inventory[selectedItem];
		if (stack.itemId < 0 || stack.itemId >= ItemDefinitionCount || stack.quantity <= 0) return;
		const ItemDefinition& item = ItemDefinitions[stack.itemId];
		if (item.kind == ItemKind::Consumable)
		{
			if (playerStats.health >= playerStats.maxHealth)
			{
				MessageBoxW(hwnd, L"Health is already full. Save the tonic for later.", L"Inventory", MB_OK | MB_ICONINFORMATION);
				return;
			}
			playerStats.health = (std::min)(playerStats.maxHealth, playerStats.health + 25);
			if (--inventory[selectedItem].quantity == 0)
			{
				inventory.erase(inventory.begin() + selectedItem);
				if (selectedItem >= static_cast<int>(inventory.size())) selectedItem = static_cast<int>(inventory.size()) - 1;
			}
			MessageBoxW(hwnd, L"Redberry tonic used. Restored up to 25 health.", L"Inventory", MB_OK | MB_ICONINFORMATION);
			return;
		}
		switch (item.kind)
		{
		case ItemKind::Weapon: equippedWeapon = stack.itemId; break;
		case ItemKind::Armor: equippedArmor = stack.itemId; break;
		case ItemKind::OffHand: equippedOffHand = stack.itemId; break;
		case ItemKind::Consumable: return;
		}
		const std::wstring message = std::wstring(item.name) + L" equipped.";
		MessageBoxW(hwnd, message.c_str(), L"Equipment", MB_OK | MB_ICONINFORMATION);
	}

	void TryPickupNearbyItem(HWND hwnd)
	{
		for (int y = 0; y < activeMapHeight; ++y)
			for (int x = 0; x < activeMapWidth; ++x)
				if (map[y][x] == 5 && abs(x - playerX) + abs(y - playerY) <= 1)
				{
					map[y][x] = 0;
					AddInventoryItem(2, 1);
					MessageBoxW(hwnd, L"Redberry tonic added to your inventory.", L"Item picked up", MB_OK | MB_ICONINFORMATION);
					return;
				}
		MessageBoxW(hwnd, L"There are no items close enough to pick up. Move next to an item first.", L"Nothing nearby", MB_OK | MB_ICONINFORMATION);
	}
	void ProcessEnteredTile(HWND hwnd, int x, int y)
	{
		if (map[y][x] == 4) ResolveNpcEncounter(hwnd, x, y);
		else if (map[y][x] == 5)
		{
			map[y][x] = 0;
			AddInventoryItem(2, 1);
			MessageBoxW(hwnd, L"Redberry tonic added to your inventory.", L"Item picked up", MB_OK | MB_ICONINFORMATION);
		}
		else if (map[y][x] == 6) RunTrigger(hwnd, x, y);
	}

	void ResolveNpcEncounter(HWND hwnd, int x, int y)
	{
		NpcState& npc = npcStates[y][x];
		int playerDamage = 12;
		std::wstring playerAction = L"You strike";
		if (playerStats.mana >= 10)
		{
			playerStats.mana -= 10;
			playerDamage = 22;
			playerAction = L"Your mana-powered strike hits";
		}
		npc.stats.health = (std::max)(0, npc.stats.health - playerDamage);
		if (npc.stats.health == 0)
		{
			map[y][x] = 0;
			const std::wstring message = playerAction + L" the " + npc.name + L" for " + std::to_wstring(playerDamage) +
				L" damage. The creature is defeated. Your health: " + std::to_wstring(playerStats.health) + L"/" +
				std::to_wstring(playerStats.maxHealth) + L", mana: " + std::to_wstring(playerStats.mana) + L"/" + std::to_wstring(playerStats.maxMana) + L".";
			MessageBoxW(hwnd, message.c_str(), L"Encounter won", MB_OK | MB_ICONINFORMATION);
			return;
		}

		int npcDamage = 6;
		std::wstring npcAction = L"The " + npc.name + L" claws you";
		if (npc.stats.mana >= 5)
		{
			npc.stats.mana -= 5;
			npcDamage = 10;
			npcAction = L"The " + npc.name + L" casts a spell and hits you";
		}
		playerStats.health = (std::max)(0, playerStats.health - npcDamage);
		const std::wstring message = playerAction + L" the " + npc.name + L" for " + std::to_wstring(playerDamage) +
			L" damage. " + npcAction + L" for " + std::to_wstring(npcDamage) + L" damage. Your health: " +
			std::to_wstring(playerStats.health) + L"/" + std::to_wstring(playerStats.maxHealth) + L", mana: " +
			std::to_wstring(playerStats.mana) + L"/" + std::to_wstring(playerStats.maxMana) + L". " + npc.name + L": health " +
			std::to_wstring(npc.stats.health) + L"/" + std::to_wstring(npc.stats.maxHealth) + L", mana " +
			std::to_wstring(npc.stats.mana) + L"/" + std::to_wstring(npc.stats.maxMana) + L".";
		MessageBoxW(hwnd, message.c_str(), playerStats.health == 0 ? L"You are down" : L"Encounter", MB_OK | (playerStats.health == 0 ? MB_ICONWARNING : MB_ICONINFORMATION));
	}

		bool RunSceneScript(HWND hwnd, const std::wstring& filename, std::wstring& error)
	{
		if (scriptDepth >= 8) { error = L"Scene script nesting exceeds the limit of 8."; return false; }
		JsonValue document;
		if (!LoadSceneDocument(filename, document, error)) return false;
		std::vector<SceneAction> actions;
		if (!CompileSceneActions(document, actions, error)) return false;
		const std::wstring sceneName = JsonProperty(document, L"scene")->string;
		++scriptDepth;
		for (size_t i = 0; i < actions.size(); ++i)
		{
			const SceneAction& action = actions[i];
			switch (action.type)
			{
			case SceneActionType::Dialogue:
				MessageBoxW(hwnd, action.text.c_str(), (action.title.empty() ? sceneName : action.title).c_str(), MB_OK | MB_ICONINFORMATION);
				break;
			case SceneActionType::Move:
			{
				if (action.x >= activeMapWidth || action.y >= activeMapHeight)
				{
					error = L"Move action " + std::to_wstring(i + 1) + L" targets a tile outside the current zone.";
					--scriptDepth; return false;
				}
				while (playerY != action.y || playerX != action.x)
				{
					int nextX = playerX, nextY = playerY;
					if (nextY != action.y) nextY += nextY < action.y ? 1 : -1;
					else if (nextX != action.x) nextX += nextX < action.x ? 1 : -1;
					if (map[nextY][nextX] == 1 || map[nextY][nextX] == 2)
					{
						error = L"Move action " + std::to_wstring(i + 1) + L" is blocked by impassable terrain.";
						--scriptDepth; return false;
					}
					playerX = nextX; playerY = nextY;
					ProcessEnteredTile(hwnd, nextX, nextY);
				}
				InvalidateRect(hwnd, nullptr, FALSE);
				break;
			}
			case SceneActionType::GiveItem:
				AddInventoryItem(action.itemId, action.amount);
				break;
			case SceneActionType::GiveCurrency:
			{
				const uint64_t total = static_cast<uint64_t>(gold) * 10000 + static_cast<uint64_t>(silver) * 100 + copper +
					static_cast<uint64_t>(action.gold) * 10000 + static_cast<uint64_t>(action.silver) * 100 + action.copper;
				if (total / 10000 > static_cast<uint64_t>((std::numeric_limits<int>::max)()))
				{
					error = L"Currency reward exceeds the supported balance limit.";
					--scriptDepth; return false;
				}
				gold = static_cast<int>(total / 10000);
				silver = static_cast<int>((total % 10000) / 100);
				copper = static_cast<int>(total % 100);
				break;
			}
			case SceneActionType::Heal:
				playerStats.health = static_cast<int>((std::min)(static_cast<long long>(playerStats.maxHealth), static_cast<long long>(playerStats.health) + action.health));
				playerStats.mana = static_cast<int>((std::min)(static_cast<long long>(playerStats.maxMana), static_cast<long long>(playerStats.mana) + action.mana));
				break;
			case SceneActionType::SetFlag:
				gameFlags[action.id] = action.value;
				break;
			case SceneActionType::QuestStart:
				StartQuest(action.id, action.title, action.description, action.objective, action.amount);
				break;
			case SceneActionType::QuestProgress:
			{
				const int questIndex = FindQuest(action.id);
				if (questIndex < 0)
				{
					error = L"Quest progress action " + std::to_wstring(i + 1) + L" refers to an unknown quest ID.";
					--scriptDepth; return false;
				}
				QuestState& quest = quests[questIndex];
				quest.progress = (std::min)(quest.required, quest.progress + action.amount);
				if (quest.progress >= quest.required) quest.complete = true;
				selectedQuest = questIndex;
				break;
			}
			case SceneActionType::QuestComplete:
			{
				const int questIndex = FindQuest(action.id);
				if (questIndex < 0)
				{
					error = L"Quest completion action " + std::to_wstring(i + 1) + L" refers to an unknown quest ID.";
					--scriptDepth; return false;
				}
				quests[questIndex].progress = quests[questIndex].required;
				quests[questIndex].complete = true;
				selectedQuest = questIndex;
				break;
			}
			case SceneActionType::LoadZone:
				if (!LoadZoneFile(ResolveContentPath(action.text).wstring(), error))
				{
					error = L"Zone load action " + std::to_wstring(i + 1) + L" failed: " + error;
					--scriptDepth; return false;
				}
				break;
			case SceneActionType::SetTile:
				if (action.x >= activeMapWidth || action.y >= activeMapHeight)
				{
					error = L"setTile action " + std::to_wstring(i + 1) + L" targets a tile outside the current zone.";
					--scriptDepth; return false;
				}
				map[action.y][action.x] = action.tile;
				mainTriggers[action.y][action.x] = TriggerData{};
				if (action.tile == 6) mainTriggers[action.y][action.x] = MakeTriggerData(TriggerType::Quest);
				break;
			}
		}
		--scriptDepth;
		InvalidateRect(hwnd, nullptr, FALSE);
		return true;
	}
	COLORREF TileColor(int type)
	{
		switch (type)
		{
		case 1: return Water;
		case 2: return Stone;
		case 3: return Forest;
		case 4: return Creature;
		case 5: return Item;
        case 6: return RGB(131, 92, 176);
		default: return Green;
		}
	}

	void DrawHero(HDC dc, int x, int y, int size)
	{
		const COLORREF tunicColors[] = { RGB(64, 87, 130), RGB(105, 70, 116), RGB(69, 112, 82), RGB(142, 83, 56) };
		Fill(dc, x + size / 4, y + size / 3, size / 2, size / 2, tunicColors[characterAppearance]);
		Fill(dc, x + size / 3, y + size / 8, size / 3, size / 4, RGB(224, 184, 145));
		Fill(dc, x + size / 4, y + size - size / 5, size / 5, size / 5, RGB(52, 48, 48));
		Fill(dc, x + size / 2, y + size - size / 5, size / 5, size / 5, RGB(52, 48, 48));
		Fill(dc, x + size / 2, y + size / 2, size / 5, size / 12, Gold);
	}

	void DrawMainWindow(HDC dc, RECT client)
	{
		InitializeMaps();
		Fill(dc, 0, 0, client.right, client.bottom, Background);
		Fill(dc, 0, 0, client.right, 76, RGB(24, 31, 41));
		DrawTextAt(dc, 28, 17, L"FOR THE REALM", Gold, 24, true);
		DrawTextAt(dc, 30, 48, L"2D RPG ENGINE  /  BUILD YOUR WORLD", Muted, 11, true);
		Button(dc, 420, 20, 92, 38, L"PLAY", currentScreen == Screen::Play);
		Button(dc, 522, 20, 130, 38, L"CHARACTER", currentScreen == Screen::Character);
		Button(dc, 662, 20, 112, 38, L"INVENTORY", currentScreen == Screen::Inventory);
		Button(dc, 784, 20, 100, 38, L"QUESTS", currentScreen == Screen::Quests);
		Button(dc, 930, 20, 250, 38, L"OPEN CONTENT STUDIO");

		if (currentScreen == Screen::Play)
		{
			DrawTextAt(dc, 30, 98, activeZoneName, Gold, 19, true);
			DrawTextAt(dc, 31, 124, L"Zone  /  " + activeZoneName + L"  /  WASD or arrow keys to explore", Muted, 13);
			const int tileSize = 28, originX = 36, originY = 165;
			for (int y = 0; y < activeMapHeight; ++y)
			{
				for (int x = 0; x < activeMapWidth; ++x)
				{
					const int px = originX + x * tileSize, py = originY + y * tileSize;
					Fill(dc, px, py, tileSize - 2, tileSize - 2, TileColor(map[y][x]));
					if (map[y][x] == 3)
					{
						Fill(dc, px + 9, py + 7, 10, 17, RGB(35, 69, 49));
						Fill(dc, px + 6, py + 4, 17, 7, RGB(53, 104, 67));
					}
					else if (map[y][x] == 4)
					{
						Fill(dc, px + 6, py + 9, 15, 13, RGB(119, 56, 49));
						Fill(dc, px + 8, py + 7, 4, 4, Gold);
					}
					else if (map[y][x] == 5)
					{
						Fill(dc, px + 11, py + 9, 7, 11, Gold);
					}
					if (map[y][x] == 6) DrawTextAt(dc, px + 9, py + 5, L"T", RGB(255, 239, 191), 15, true);
                    if (x == playerX && y == playerY) DrawHero(dc, px + 2, py + 2, 24);
				}
			}
			const int sidebarX = originX + activeMapWidth * tileSize + 26;
			Fill(dc, sidebarX, 164, 268, 506, Panel);
			DrawTextAt(dc, sidebarX + 18, 182, L"ADVENTURER", Gold, 16, true);
			DrawHero(dc, sidebarX + 18, 216, 50);
			DrawTextAt(dc, sidebarX + 80, 222, characterName, Text, 17, true);
			DrawTextAt(dc, sidebarX + 80, 247, std::wstring(RaceNames[characterRace]) + L" " + ClassNames[characterClass], Muted, 13);
			DrawTextAt(dc, sidebarX + 18, 295, L"VITALS", Gold, 13, true);
			DrawTextAt(dc, sidebarX + 18, 322, L"Health " + std::to_wstring(playerStats.health) + L"/" + std::to_wstring(playerStats.maxHealth), Text, 13); Fill(dc, sidebarX + 88, 325, 142, 11, RGB(58, 64, 68)); Fill(dc, sidebarX + 88, 325, 142 * playerStats.health / playerStats.maxHealth, 11, RGB(143, 74, 65));
			DrawTextAt(dc, sidebarX + 18, 351, L"Mana " + std::to_wstring(playerStats.mana) + L"/" + std::to_wstring(playerStats.maxMana), Text, 13); Fill(dc, sidebarX + 88, 354, 142, 11, RGB(58, 64, 68)); Fill(dc, sidebarX + 88, 354, 142 * playerStats.mana / playerStats.maxMana, 11, RGB(74, 118, 157));
			DrawTextAt(dc, sidebarX + 18, 395, L"PURSE", Gold, 13, true);
			DrawTextAt(dc, sidebarX + 18, 422, std::to_wstring(gold) + L" gold  /  " + std::to_wstring(silver) + L" silver  /  " + std::to_wstring(copper) + L" copper", Text, 12);
			DrawTextAt(dc, sidebarX + 18, 466, L"NEARBY", Gold, 13, true);
			DrawTextAt(dc, sidebarX + 18, 493, L"A redberry tonic glints in the grass.", Muted, 12);
			int nearestNpcX = -1, nearestNpcY = -1, nearestNpcDistance = 6;
			for (int npcY = 0; npcY < activeMapHeight; ++npcY)
				for (int npcX = 0; npcX < activeMapWidth; ++npcX)
					if (map[npcY][npcX] == 4)
					{
						const int distance = abs(npcX - playerX) + abs(npcY - playerY);
						if (distance < nearestNpcDistance) { nearestNpcDistance = distance; nearestNpcX = npcX; nearestNpcY = npcY; }
					}
			if (nearestNpcX >= 0)
			{
				const NpcState& npc = npcStates[nearestNpcY][nearestNpcX];
				DrawTextAt(dc, sidebarX + 18, 518, npc.name, Muted, 11);
				DrawTextAt(dc, sidebarX + 18, 534, L"Health " + std::to_wstring(npc.stats.health) + L"/" + std::to_wstring(npc.stats.maxHealth) +
					L"  Mana " + std::to_wstring(npc.stats.mana) + L"/" + std::to_wstring(npc.stats.maxMana), Muted, 11);
			}
			else DrawTextAt(dc, sidebarX + 18, 524, L"No nearby creatures.", Muted, 12);
			Button(dc, sidebarX + 18, 566, 230, 40, L"PICK UP NEARBY ITEM");
			Button(dc, sidebarX + 18, 614, 230, 40, L"REST AT CAMP");
			DrawTextAt(dc, 36, 684, L"Move with WASD / arrows. Gold trigger tiles transition, start encounters, or fire events.", Muted, 12);
		}
		else if (currentScreen == Screen::Character)
		{
			DrawTextAt(dc, 40, 112, L"CHARACTER DESIGNER", Gold, 22, true);
			DrawTextAt(dc, 42, 145, L"Shape your hero before setting out. Click a choice to cycle through options.", Muted, 14);
			Fill(dc, 42, 190, 360, 460, Panel);
			DrawTextAt(dc, 72, 220, L"YOUR HERO", Gold, 15, true);
			DrawHero(dc, 174, 280, 100);
			DrawTextAt(dc, 102, 410, characterName, Text, 22, true);
			DrawTextAt(dc, 105, 443, std::wstring(RaceNames[characterRace]) + L" " + ClassNames[characterClass], Muted, 15);
			Button(dc, 84, 500, 280, 42, L"CHANGE APPEARANCE");
			Button(dc, 84, 554, 280, 42, L"RENAME (TYPE ON KEYBOARD)");
			Fill(dc, 436, 190, 610, 460, Panel);
			DrawTextAt(dc, 468, 220, L"IDENTITY", Gold, 15, true);
			DrawTextAt(dc, 468, 265, L"Race", Muted, 14); Button(dc, 600, 250, 380, 44, RaceNames[characterRace]);
			DrawTextAt(dc, 468, 335, L"Calling", Muted, 14); Button(dc, 600, 320, 380, 44, ClassNames[characterClass]);
			DrawTextAt(dc, 468, 408, L"ATTRIBUTES", Gold, 15, true);
			DrawTextAt(dc, 468, 448, L"Might         12       A sturdy foundation for melee combat.", Text, 14);
			DrawTextAt(dc, 468, 485, L"Wits             10       Knowledge, mana, and arcane skill.", Text, 14);
			DrawTextAt(dc, 468, 522, L"Agility          11       Speed, precision, and nimble defense.", Text, 14);
			DrawTextAt(dc, 468, 590, L"Name: type letters while this screen is open (Backspace to edit).", Muted, 12);
		}
		else if (currentScreen == Screen::Inventory)
		{
			DrawTextAt(dc, 40, 112, L"PLAYER INVENTORY", Gold, 22, true);
			DrawTextAt(dc, 42, 145, L"Select a stack to use consumables or equip weapons and armor.", Muted, 14);
			Fill(dc, 42, 190, 620, 458, Panel);
			DrawTextAt(dc, 72, 220, L"BACKPACK  /  " + std::to_wstring(inventory.size()) + L" item stacks", Gold, 15, true);
			if (inventory.empty())
				DrawTextAt(dc, 88, 280, L"Your backpack is empty. Explore to find supplies.", Muted, 13);
			for (int i = 0; i < static_cast<int>(inventory.size()) && i < 4; ++i)
			{
				const int y = 264 + i * 78;
				const InventoryStack& stack = inventory[i];
				if (stack.itemId < 0 || stack.itemId >= ItemDefinitionCount) continue;
				Button(dc, 68, y, 560, 60, ItemDefinitions[stack.itemId].name, selectedItem == i);
				DrawTextAt(dc, 88, y + 36, ItemDefinitions[stack.itemId].description, Muted, 12);
				DrawTextAt(dc, 570, y + 8, L"x" + std::to_wstring(stack.quantity), Gold, 14, true);
				if (IsEquipped(stack.itemId)) DrawTextAt(dc, 490, y + 36, L"EQUIPPED", Gold, 10, true);
			}
			Fill(dc, 700, 190, 346, 458, Panel);
			DrawTextAt(dc, 732, 220, L"EQUIPPED GEAR", Gold, 15, true);
			const auto EquippedName = [](int itemId) -> std::wstring
			{
				return itemId >= 0 && itemId < ItemDefinitionCount ? ItemDefinitions[itemId].name : L"Empty";
			};
			DrawTextAt(dc, 732, 256, L"Weapon: " + EquippedName(equippedWeapon), Text, 12);
			DrawTextAt(dc, 732, 286, L"Armor: " + EquippedName(equippedArmor), Text, 12);
			DrawTextAt(dc, 732, 316, L"Off-hand: " + EquippedName(equippedOffHand), Text, 12);
			DrawTextAt(dc, 732, 365, L"VITALS", Gold, 13, true);
			DrawTextAt(dc, 732, 393, L"Health  " + std::to_wstring(playerStats.health) + L" / " + std::to_wstring(playerStats.maxHealth), Text, 13);
			DrawTextAt(dc, 732, 420, L"Mana     " + std::to_wstring(playerStats.mana) + L" / " + std::to_wstring(playerStats.maxMana), Text, 13);
			DrawTextAt(dc, 732, 462, L"CURRENCY", Gold, 13, true);
			DrawTextAt(dc, 732, 488, std::to_wstring(gold) + L" gold  /  " + std::to_wstring(silver) + L" silver", Text, 12);
			DrawTextAt(dc, 732, 512, std::to_wstring(copper) + L" copper", Text, 12);
			Button(dc, 732, 550, 280, 44, L"USE / EQUIP SELECTED ITEM");
			DrawTextAt(dc, 732, 608, L"Tonic restores up to 25 health.", Muted, 11);
		}
		else
		{
			DrawTextAt(dc, 40, 112, L"QUEST LOG", Gold, 22, true);
			DrawTextAt(dc, 42, 145, L"Quest triggers and scene scripts update your objectives here.", Muted, 14);
			Fill(dc, 42, 190, 450, 458, Panel);
			DrawTextAt(dc, 70, 220, L"ADVENTURES", Gold, 15, true);
			if (quests.empty()) DrawTextAt(dc, 70, 270, L"No quests yet. Find a quest trigger or run a scene.", Muted, 13);
			for (int i = 0; i < static_cast<int>(quests.size()) && i < 5; ++i)
			{
				const int y = 258 + i * 70;
				Button(dc, 66, y, 400, 54, quests[i].title.c_str(), selectedQuest == i);
				DrawTextAt(dc, 82, y + 34, quests[i].complete ? L"Completed" : L"In progress", quests[i].complete ? Gold : Muted, 11);
			}
			Fill(dc, 520, 190, 526, 458, Panel);
			DrawTextAt(dc, 554, 220, L"QUEST DETAILS", Gold, 15, true);
			if (selectedQuest >= 0 && selectedQuest < static_cast<int>(quests.size()))
			{
				const QuestState& quest = quests[selectedQuest];
				DrawTextAt(dc, 554, 266, quest.title, Text, 19, true);
				DrawTextAt(dc, 554, 300, L"ID: " + quest.id, Muted, 12);
				DrawTextAt(dc, 554, 354, quest.description, Text, 14);
				DrawTextAt(dc, 554, 410, L"OBJECTIVE", Gold, 13, true);
				DrawTextAt(dc, 554, 438, quest.objective, Text, 14);
				DrawTextAt(dc, 554, 486, L"Progress: " + std::to_wstring(quest.progress) + L" / " + std::to_wstring(quest.required), Text, 14);
				DrawTextAt(dc, 554, 526, quest.complete ? L"Status: Complete" : L"Status: In progress", quest.complete ? Gold : Muted, 13, true);
			}
			else DrawTextAt(dc, 554, 270, L"Select a quest to review its objective and progress.", Muted, 13);
		}
				Fill(dc, 0, client.bottom - 34, client.right, 34, RGB(24, 31, 41));
		DrawTextAt(dc, 24, client.bottom - 26, L"FOR THE REALM  |  Native Windows 2D RPG toolkit", Muted, 11);
		DrawTextAt(dc, client.right - 220, client.bottom - 26, L"F1  Help      ESC  Exit", Muted, 11);
	}

		void DrawStudioWindow(HDC dc, RECT client)
	{
		InitializeMaps();
		Fill(dc, 0, 0, client.right, client.bottom, Background);
		Fill(dc, 0, 0, client.right, 72, RGB(24, 31, 41));
		DrawTextAt(dc, 24, 14, L"REALM CONTENT STUDIO", Gold, 23, true);
		DrawTextAt(dc, 26, 44, L"ZONE EDITOR  /  Paint a map, place encounters, export your zone", Muted, 12);
		DrawTextAt(dc, 28, 91, L"PALETTE", Gold, 14, true);
		for (int i = 0; i < 7; ++i)
		{
			const int x = 28 + i * 128;
			Button(dc, x, 118, 116, 38, BrushNames[i], static_cast<int>(activeBrush) == i);
			Fill(dc, x + 91, 127, 18, 18, TileColor(i));
		}
		const int tileSize = 34, originX = 30, originY = 180;
		DrawTextAt(dc, originX, 161, L"GREENHOLLOW / ZONE 01", Muted, 12, true);
		for (int y = 0; y < StudioMapHeight; ++y)
		{
			for (int x = 0; x < StudioMapWidth; ++x)
			{
				const int tile = studioMap[y][x];
				const int px = originX + x * tileSize, py = originY + y * tileSize;
				Fill(dc, px, py, tileSize - 2, tileSize - 2, TileColor(tile));
				if (tile == 3)
				{
					Fill(dc, px + 10, py + 7, 13, 22, RGB(35, 69, 49));
					Fill(dc, px + 6, py + 4, 21, 8, RGB(53, 104, 67));
				}
				if (tile == 4) Fill(dc, px + 9, py + 9, 15, 15, RGB(119, 56, 49));
				if (tile == 5) Fill(dc, px + 12, py + 10, 9, 13, Gold);
				if (tile == 6) DrawTextAt(dc, px + 10, py + 6, L"T", RGB(255, 239, 191), 18, true);
				if (x == selectedTriggerX && y == selectedTriggerY)
				{
					HPEN pen = CreatePen(PS_SOLID, 2, Gold);
					HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
					HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(dc, GetStockObject(HOLLOW_BRUSH)));
					Rectangle(dc, px + 1, py + 1, px + tileSize - 2, py + tileSize - 2);
					SelectObject(dc, oldBrush);
					SelectObject(dc, oldPen);
					DeleteObject(pen);
				}
			}
		}
		const int panelX = originX + StudioMapWidth * tileSize + 30;
		Fill(dc, panelX, 180, 300, 500, Panel);
		DrawTextAt(dc, panelX + 22, 202, L"ZONE PROPERTIES", Gold, 15, true);
		DrawTextAt(dc, panelX + 22, 244, L"Zone name", Muted, 12);
		Button(dc, panelX + 20, 264, 258, 38, L"Greenhollow");
		DrawTextAt(dc, panelX + 22, 322, L"Canvas", Muted, 12);
		DrawTextAt(dc, panelX + 22, 346, L"22 x 14 tiles  /  32 px grid", Text, 13);
		DrawTextAt(dc, panelX + 22, 390, L"CONTENT COUNTS", Gold, 13, true);
		int creatures = 0, items = 0, waterTiles = 0, triggers = 0;
		for (int y = 0; y < StudioMapHeight; ++y)
			for (int x = 0; x < StudioMapWidth; ++x)
			{
				creatures += studioMap[y][x] == 4;
				items += studioMap[y][x] == 5;
				waterTiles += studioMap[y][x] == 1;
				triggers += studioMap[y][x] == 6;
			}
		DrawTextAt(dc, panelX + 22, 418, L"Creatures: " + std::to_wstring(creatures) + L"  Items: " + std::to_wstring(items), Text, 12);
		DrawTextAt(dc, panelX + 22, 442, L"Water tiles: " + std::to_wstring(waterTiles) + L"  Triggers: " + std::to_wstring(triggers), Text, 12);
		DrawTextAt(dc, panelX + 22, 485, L"TRIGGER CONFIGURATION", Gold, 13, true);
		if (selectedTriggerX >= 0 && selectedTriggerY >= 0 && studioMap[selectedTriggerY][selectedTriggerX] == 6)
		{
			const TriggerData& trigger = studioTriggers[selectedTriggerY][selectedTriggerX];
			DrawTextAt(dc, panelX + 22, 508, L"Tile " + std::to_wstring(selectedTriggerX) + L", " + std::to_wstring(selectedTriggerY), Muted, 11);
			Button(dc, panelX + 20, 526, 258, 36, TriggerTypeNames[static_cast<int>(trigger.type)]);
			DrawTextAt(dc, panelX + 22, 570, L"Target / event ID (editable)", Muted, 11);
		}
		else
		{
			DrawTextAt(dc, panelX + 22, 516, L"Choose the Trigger brush, then paint a tile.", Muted, 11);
			DrawTextAt(dc, panelX + 22, 537, L"Select a trigger to edit its action and target.", Muted, 11);
		}
		Button(dc, panelX + 20, 632, 258, 38, L"SAVE ZONE FILE");
		Fill(dc, 0, client.bottom - 32, client.right, 32, RGB(24, 31, 41));
		DrawTextAt(dc, 22, client.bottom - 24, L"Triggers: load zone / encounter / custom event / quest / JSON scene", Muted, 11);
	}
		void SaveStudioMap(HWND hwnd)
	{
		wchar_t path[MAX_PATH] = L"Greenhollow.zone.csv";
		OPENFILENAMEW dialog{};
		dialog.lStructSize = sizeof(dialog);
		dialog.hwndOwner = hwnd;
		dialog.lpstrFilter = L"ForTheRealm zone files (*.zone.csv)\0*.zone.csv\0CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
		dialog.lpstrFile = path;
		dialog.nMaxFile = MAX_PATH;
		dialog.lpstrDefExt = L"csv";
		dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if (!GetSaveFileNameW(&dialog)) return;

		std::wofstream file{ std::filesystem::path(path) };
		if (!file)
		{
			MessageBoxW(hwnd, L"Could not create the zone file. Check the destination and try again.", L"Save failed", MB_OK | MB_ICONERROR);
			return;
		}
		file << L"ForTheRealm Zone,3\nName," << EscapeCsvField(L"Greenhollow")
			<< L"\nWidth," << StudioMapWidth << L"\nHeight," << StudioMapHeight << L"\nTiles\n";
		for (int y = 0; y < StudioMapHeight; ++y)
		{
			for (int x = 0; x < StudioMapWidth; ++x)
				file << studioMap[y][x] << (x + 1 == StudioMapWidth ? L'\n' : L',');
		}
		file << L"Triggers\n";
		for (int y = 0; y < StudioMapHeight; ++y)
			for (int x = 0; x < StudioMapWidth; ++x)
				if (studioMap[y][x] == 6)
				{
					const TriggerData& trigger = studioTriggers[y][x];
					if (trigger.target.empty())
					{
						MessageBoxW(hwnd, L"Every trigger needs a target or event ID before the zone can be saved.", L"Trigger target required", MB_OK | MB_ICONWARNING);
						return;
					}
					file << x << L',' << y << L',' << static_cast<int>(trigger.type) << L',' << EscapeCsvField(trigger.target) << L'\n';
				}
		file.close();
		if (!file)
		{
			MessageBoxW(hwnd, L"An error occurred while writing the zone file.", L"Save failed", MB_OK | MB_ICONERROR);
			return;
		}
		MessageBoxW(hwnd, L"Zone and trigger events exported successfully.", L"ForTheRealm Content Studio", MB_OK | MB_ICONINFORMATION);
	}
	ATOM RegisterGameClass(HINSTANCE instance, const wchar_t* className, WNDPROC procedure, UINT menuResource = 0)
	{
		WNDCLASSEXW wc{};
		wc.cbSize = sizeof(wc);
		wc.style = CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = procedure;
		wc.hInstance = instance;
		wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(IDI_FORTHEREALM));
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
		wc.lpszMenuName = menuResource ? MAKEINTRESOURCEW(menuResource) : nullptr;
		wc.lpszClassName = className;
		wc.hIconSm = LoadIcon(instance, MAKEINTRESOURCE(IDI_SMALL));
		return RegisterClassExW(&wc);
	}

	LRESULT CALLBACK MainWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(hwnd, &ps);
			RECT client{};
			GetClientRect(hwnd, &client);
			DrawMainWindow(dc, client);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_LBUTTONDOWN:
		{
			const int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
			if (y >= 20 && y <= 60)
			{
				if (x >= 420 && x < 512) currentScreen = Screen::Play;
				else if (x >= 522 && x < 652) currentScreen = Screen::Character;
				else if (x >= 662 && x < 774) currentScreen = Screen::Inventory;
				else if (x >= 784 && x < 884) currentScreen = Screen::Quests;
				else if (x >= 930 && x < 1180)
				{
					if (!studioWindow || !IsWindow(studioWindow))
						studioWindow = CreateWindowW(L"ForTheRealmContentStudio", L"ForTheRealm Content Studio | Zone Editor",
							WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1250, 760, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
					if (studioWindow) { ShowWindow(studioWindow, SW_SHOW); SetForegroundWindow(studioWindow); }
				}
			}
			else if (currentScreen == Screen::Play)
			{
				const int mapX = 36, mapY = 165, tileSize = 28;
				const int sidebarX = mapX + activeMapWidth * tileSize + 26;
				if (x >= mapX && y >= mapY && x < mapX + activeMapWidth * tileSize && y < mapY + activeMapHeight * tileSize)
				{
					const int tx = (x - mapX) / tileSize, ty = (y - mapY) / tileSize;
					if (playerStats.health > 0 && map[ty][tx] != 1 && map[ty][tx] != 2)
					{
						playerX = tx; playerY = ty;
						ProcessEnteredTile(hwnd, tx, ty);
					}
				}
				else if (x >= sidebarX + 18 && x <= sidebarX + 248 && y >= 566 && y < 606) TryPickupNearbyItem(hwnd);
				else if (x >= sidebarX + 18 && x <= sidebarX + 248 && y >= 614 && y < 654) { playerStats.health = playerStats.maxHealth; playerStats.mana = playerStats.maxMana; MessageBoxW(hwnd, L"You rest by the campfire. Health and mana restored.", L"Camp", MB_OK | MB_ICONINFORMATION); }
			}
			else if (currentScreen == Screen::Character)
			{
				if (x >= 600 && x <= 1000 && y >= 250 && y <= 294) characterRace = (characterRace + 1) % 4;
				else if (x >= 600 && x <= 1000 && y >= 320 && y <= 364) characterClass = (characterClass + 1) % 4;
			else if (x >= 84 && x <= 364 && y >= 500 && y <= 542) characterAppearance = (characterAppearance + 1) % 4;
				else if (x >= 84 && x <= 364 && y >= 554 && y <= 596) { characterName.clear(); SetFocus(hwnd); }
			}
			else if (currentScreen == Screen::Inventory)
			{
				if (x >= 68 && x <= 628) for (int i = 0; i < static_cast<int>(inventory.size()) && i < 4; ++i) if (y >= 264 + i * 78 && y < 324 + i * 78) selectedItem = i;
				if (x >= 732 && x <= 1012 && y >= 550 && y <= 594)
					UseOrEquipSelectedItem(hwnd);
			}
			else if (currentScreen == Screen::Quests && x >= 66 && x <= 466)
			{
				for (int i = 0; i < static_cast<int>(quests.size()) && i < 5; ++i)
					if (y >= 258 + i * 70 && y < 312 + i * 70) selectedQuest = i;
			}
			InvalidateRect(hwnd, nullptr, FALSE);
			return 0;
		}
		case WM_CHAR:
			if (currentScreen == Screen::Character && wParam >= 32 && wParam <= 126 && characterName.size() < 18)
			{
				characterName.push_back(static_cast<wchar_t>(wParam));
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			if (currentScreen == Screen::Character && wParam == VK_BACK && !characterName.empty())
			{
				characterName.pop_back();
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			break;
		case WM_KEYDOWN:
			if (currentScreen == Screen::Play)
			{
				int dx = 0, dy = 0;
				if (wParam == 'A' || wParam == VK_LEFT) dx = -1;
				if (wParam == 'D' || wParam == VK_RIGHT) dx = 1;
				if (wParam == 'W' || wParam == VK_UP) dy = -1;
				if (wParam == 'S' || wParam == VK_DOWN) dy = 1;
				const int nx = playerX + dx, ny = playerY + dy;
				if (playerStats.health > 0 && (dx || dy) && nx >= 0 && ny >= 0 && nx < activeMapWidth && ny < activeMapHeight && map[ny][nx] != 1 && map[ny][nx] != 2)
				{
					playerX = nx; playerY = ny;
					ProcessEnteredTile(hwnd, nx, ny);
					InvalidateRect(hwnd, nullptr, FALSE);
				}
				if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
				return 0;
			}
			if (wParam == VK_F1) MessageBoxW(hwnd, L"Explore with WASD or arrow keys. Use Character to customize your hero, Inventory for gear and currency, and Open Content Studio to edit and export zone maps.", L"ForTheRealm Help", MB_OK | MB_ICONINFORMATION);
			if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
			break;
		case WM_COMMAND:
			if (LOWORD(wParam) == IDM_ABOUT) DialogBoxW(GetModuleHandleW(nullptr), MAKEINTRESOURCE(IDD_ABOUTBOX), hwnd, [](HWND dlg, UINT msg, WPARAM wp, LPARAM) -> INT_PTR
			{
				if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) { EndDialog(dlg, LOWORD(wp)); return TRUE; }
				return msg == WM_INITDIALOG ? TRUE : FALSE;
			});
			else if (LOWORD(wParam) == IDM_EXIT) DestroyWindow(hwnd);
			else return DefWindowProc(hwnd, message, wParam, lParam);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProc(hwnd, message, wParam, lParam);
	}

		void UpdateTriggerTargetEditor()
	{
		if (!triggerTargetEdit) return;
		const bool hasSelection = selectedTriggerX >= 0 && selectedTriggerY >= 0 && studioMap[selectedTriggerY][selectedTriggerX] == 6;
		updatingTriggerEdit = true;
		if (hasSelection)
		{
			const std::wstring& target = studioTriggers[selectedTriggerY][selectedTriggerX].target;
			SetWindowTextW(triggerTargetEdit, target.c_str());
			ShowWindow(triggerTargetEdit, SW_SHOW);
		}
		else ShowWindow(triggerTargetEdit, SW_HIDE);
		updatingTriggerEdit = false;
	}

	void PaintStudioTile(int x, int y)
	{
		const int tileX = (x - 30) / 34, tileY = (y - 180) / 34;
		if (activeBrush == Brush::Trigger)
		{
			if (studioMap[tileY][tileX] != 6)
				studioTriggers[tileY][tileX] = MakeTriggerData(activeTriggerType);
			studioMap[tileY][tileX] = 6;
			selectedTriggerX = tileX;
			selectedTriggerY = tileY;
		}
		else
		{
			studioMap[tileY][tileX] = static_cast<int>(activeBrush);
			if (tileX == selectedTriggerX && tileY == selectedTriggerY)
			{
				selectedTriggerX = -1;
				selectedTriggerY = -1;
			}
		}
		UpdateTriggerTargetEditor();
	}
		LRESULT CALLBACK StudioWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_CREATE:
		{
			const int panelX = 30 + StudioMapWidth * 34 + 30;
			triggerTargetEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
				panelX + 20, 589, 258, 27, hwnd, reinterpret_cast<HMENU>(1001), GetModuleHandleW(nullptr), nullptr);
			if (!triggerTargetEdit)
				MessageBoxW(hwnd, L"The trigger target editor could not be created.", L"Content Studio error", MB_OK | MB_ICONERROR);
			else SendMessageW(triggerTargetEdit, EM_LIMITTEXT, 256, 0);
			return 0;
		}
		case WM_COMMAND:
			if (LOWORD(wParam) == 1001 && HIWORD(wParam) == EN_CHANGE && !updatingTriggerEdit &&
				selectedTriggerX >= 0 && selectedTriggerY >= 0 && studioMap[selectedTriggerY][selectedTriggerX] == 6)
			{
				const int length = GetWindowTextLengthW(triggerTargetEdit);
				std::wstring target(static_cast<size_t>(length) + 1, L'\0');
				GetWindowTextW(triggerTargetEdit, target.data(), length + 1);
				target.resize(length);
				studioTriggers[selectedTriggerY][selectedTriggerX].target = target;
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			break;
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(hwnd, &ps);
			RECT client{};
			GetClientRect(hwnd, &client);
			DrawStudioWindow(dc, client);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_LBUTTONDOWN:
		{
			const int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
			if (y >= 118 && y <= 156 && x >= 28 && x < 28 + 7 * 128)
			{
				activeBrush = static_cast<Brush>((x - 28) / 128);
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			const int originX = 30, originY = 180, tileSize = 34;
			const int panelX = originX + StudioMapWidth * tileSize + 30;
			if (x >= panelX + 20 && x <= panelX + 278 && y >= 526 && y <= 562 &&
				selectedTriggerX >= 0 && selectedTriggerY >= 0 && studioMap[selectedTriggerY][selectedTriggerX] == 6)
			{
				const int nextType = (static_cast<int>(studioTriggers[selectedTriggerY][selectedTriggerX].type) + 1) % 5;
				activeTriggerType = static_cast<TriggerType>(nextType);
				studioTriggers[selectedTriggerY][selectedTriggerX] = MakeTriggerData(activeTriggerType);
				UpdateTriggerTargetEditor();
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			if (x >= panelX + 20 && x <= panelX + 278 && y >= 632 && y <= 670)
			{
				SaveStudioMap(hwnd);
				return 0;
			}
			if (x >= originX && y >= originY && x < originX + StudioMapWidth * tileSize && y < originY + StudioMapHeight * tileSize)
			{
				PaintStudioTile(x, y);
				InvalidateRect(hwnd, nullptr, FALSE);
			}
			return 0;
		}
		case WM_MOUSEMOVE:
			if (wParam & MK_LBUTTON)
			{
				const int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
				const int originX = 30, originY = 180, tileSize = 34;
				if (x >= originX && y >= originY && x < originX + StudioMapWidth * tileSize && y < originY + StudioMapHeight * tileSize)
				{
					PaintStudioTile(x, y);
					InvalidateRect(hwnd, nullptr, FALSE);
				}
			}
			return 0;
		case WM_CLOSE:
			studioWindow = nullptr;
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			studioWindow = nullptr;
			triggerTargetEdit = nullptr;
			return 0;
		}
		return DefWindowProc(hwnd, message, wParam, lParam);
	}
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE previousInstance, LPWSTR commandLine, int showCommand)
{
	UNREFERENCED_PARAMETER(previousInstance);
	UNREFERENCED_PARAMETER(commandLine);
	RegisterGameClass(instance, L"ForTheRealmRpg", MainWndProc, IDC_FORTHEREALM);
	RegisterGameClass(instance, L"ForTheRealmContentStudio", StudioWndProc);

	HWND hwnd = CreateWindowW(L"ForTheRealmRpg", L"ForTheRealm | 2D RPG Engine", WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820, nullptr, nullptr, instance, nullptr);
	if (!hwnd) return FALSE;
	ShowWindow(hwnd, showCommand);
	UpdateWindow(hwnd);

	MSG message{};
	while (GetMessageW(&message, nullptr, 0, 0) > 0)
	{
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
	return static_cast<int>(message.wParam);
}
