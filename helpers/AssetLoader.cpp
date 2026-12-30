// AssetLoader.cpp
//
//	See AssetLoader.h. The files are read with JsonParser, XmlParser and IndexedPng, so
//	that the game does not need new libraries.
//
/////////////////////////////////////////////////////////////////////////////

#include <cstdlib>
#include <cstring>

#include <SDL2/SDL.h>

#include "AssetLoader.h"
#include "IndexedPng.h"
#include "JsonParser.h"
#include "TextUtils.h"
#include "XmlParser.h"

using namespace Abadia;
using TextUtils::toString;

namespace {

const size_t kReadBlockSize = 16384;

// folders and files inside the assets folder
const std::string kTilesPrefix = "tilesets/abbey_tiles_";
const std::string kPalettesPrefix = "palettes/palettes_";
const std::string kSpritesDir = "sprites/";
const std::string kRoomsDir = "rooms/";
const std::string kRoomIndexFile = "rooms.json";
const std::string kHeightsFile = "heights.json";
const std::string kUiDir = "ui/";
const std::string kStatusFile = "status.json";
const std::string kParchmentFontFile = "parchment_font.json";
const std::string kPng = ".png";
const std::string kJson = ".json";

const char *const kSetNames[AssetLoader::NUM_SETS] = { "vga", "cpc" };

// sheets the engine draws from; the monk_<name> sheets (head + body already put
// together) are for editors and other engines: the game combines monk_heads and
// monk_bodies itself (SpriteMonje::dibuja)
const char *const kEngineSheets[] = { "guillermo", "adso", "monk_bodies", "monk_heads", "door", "objects" };
const size_t kNumEngineSheets = sizeof(kEngineSheets) / sizeof(kEngineSheets[0]);

// tilesets
const int kTilesetColumns = 16;
const int kTilePixels = AssetLoader::tileWidth * AssetLoader::tileHeight;
const int kTilesetWidth = kTilesetColumns * AssetLoader::tileWidth;
const int kTilesetHeight = AssetLoader::numTiles / kTilesetColumns * AssetLoader::tileHeight;

// sprites
const int kPixelsPerColumn = 4;				// the engine measures the width of the sprites in columns
const int kNoOffset = -1;

// rooms
const size_t kRoomCells = AssetLoader::mapWidth * AssetLoader::mapHeight;
const std::string kLayerPrefix = "depth";	// layers depth0, depth1...
const char kListSeparator = ',';
const char kFixSeparator = ';';
const int kDefaultFirstTileId = 1;
const unsigned long kTileFlagsMask = 0xf0000000ul;	// Tiled marks here the flipped and rotated tiles
const int kMaxByte = 255;

// a vga_fixes entry: x,y,field,level,value
enum FixEntry { FIX_ENTRY_X, FIX_ENTRY_Y, FIX_ENTRY_FIELD, FIX_ENTRY_LEVEL, FIX_ENTRY_VALUE, FIX_ENTRY_SIZE };

// images of the user interface, in pixels
const int kStatusBarWidth = 256;
const int kStatusBarHeight = 32;
const int kDayDigitsWidth = 24;				// 3 digits of 8x8
const int kDayDigitsHeight = 8;
const int kTitleWidth = 320;
const int kTitleHeight = 200;
const int kParchmentSize = 192;
const int kParchmentBorder = 8;

// palettes, in the order of Paleta::setGamePalette; number 0 (all black) has no name
const char *const kPaletteNames[] = { 0, "parchment", "day", "night", "lamp", "intro" };
const int kNumPalettes = sizeof(kPaletteNames) / sizeof(kPaletteNames[0]);
const int kFirstNamedPalette = 1;
const int kPaletteColours = 256;
const int kColourComponents = 3;			// red, green, blue
const int kPaletteSize = kPaletteColours * kColourComponents;

// status bar font: one byte per row, the highest bit is the leftmost pixel
const int kGlyphWidth = 8;
const int kGlyphHeight = 8;
const int kLeftmostPixel = 0x80;
const int kNumStatusGlyphs = 128;
const int kDefaultFirstCode = 32;
const int kDefaultFontColumns = 16;

// texts of the status bar
const size_t kNumDayPeriods = 7;
const size_t kDayPeriodLength = 7;
const size_t kNumDays = 7;
const size_t kDayDigits = 3;

// parchment font: each glyph ends with a byte 0xF0 + advance
const UINT8 kEndOfGlyph = 0xf0;

// height blocks: the first byte holds the kind of block and whether it uses the long form
const int kHeightKindMask = 0x07;
const int kMaxHeightKind = 5;
const int kHeightLongForm = 0x08;
const size_t kShortBlockSize = 4;
const size_t kLongBlockSize = 5;
const UINT8 kEndOfHeights = 0xff;
const int kMirrorFloor = 2;					// the floor of the room of the mirror

bool readFile(const std::string &path, std::vector<UINT8> &out)
{
	out.clear();
	// SDL_RWops also reads from the apk on Android, like UncompressedLoader does
	SDL_RWops *file = SDL_RWFromFile(path.c_str(), "rb");
	if (!file) return false;
	Sint64 size = SDL_RWsize(file);
	if (size > 0) {
		out.resize((size_t)size);
		if (SDL_RWread(file, &out[0], (size_t)size, 1) != 1) out.clear();
	} else {
		// the size is not known
		UINT8 block[kReadBlockSize];
		size_t read;
		while ((read = SDL_RWread(file, block, 1, sizeof(block))) > 0) out.insert(out.end(), block, block + read);
	}
	SDL_RWclose(file);
	return !out.empty();
}

bool readText(const std::string &path, std::string &out)
{
	std::vector<UINT8> data;
	if (!readFile(path, data)) return false;
	out.assign(data.begin(), data.end());
	return true;
}

std::string sizeText(int w, int h)
{
	return toString(w) + "x" + toString(h);
}

bool isInRange(int value, int limit)
{
	return value >= 0 && value < limit;
}

int intMember(const JsonValue &object, const std::string &key, int defaultValue)
{
	const JsonValue *member = object.get(key);
	return member ? member->asInt(defaultValue) : defaultValue;
}

int intAttribute(const XmlNode &node, const std::string &name, int defaultValue)
{
	const std::string *value = node.attribute(name);
	return value ? atoi(value->c_str()) : defaultValue;
}

// custom property of a Tiled map or layer: value="..." or, for multi-line strings, the
// text of the element; 0 if there is none with that name
const std::string *tiledProperty(const XmlNode &node, const std::string &name)
{
	const XmlNode *properties = node.child("properties");
	if (!properties) return 0;
	for (size_t i = 0; i < properties->children.size(); i++) {
		const XmlNode &property = properties->children[i];
		const std::string *propertyName = property.attribute("name");
		if (property.name == "property" && propertyName && *propertyName == name) {
			const std::string *value = property.attribute("value");
			return value ? value : &property.text;
		}
	}
	return 0;
}

// number of a layer depth0, depth1..., or -1 if it is another layer
int depthLevel(const XmlNode &layer)
{
	const std::string *name = layer.attribute("name");
	if (layer.name != "layer" || !name || name->size() != kLayerPrefix.size() + 1 ||
	    !TextUtils::startsWith(*name, 0, kLayerPrefix)) return -1;
	int level = (*name)[kLayerPrefix.size()] - '0';
	return isInRange(level, AssetLoader::levels) ? level : -1;
}

void appendBytes(const JsonValue &list, std::vector<UINT8> &out)
{
	for (size_t i = 0; i < list.items.size(); i++) out.push_back((UINT8)list.items[i].asInt());
}

}	// namespace

/////////////////////////////////////////////////////////////////////////////
// loading
/////////////////////////////////////////////////////////////////////////////

AssetLoader::AssetLoader() : loaded(false), parchmentDefault(-1)
{
}

bool AssetLoader::fail(const std::string &msg)
{
	error = msg;
	loaded = false;
	for (int s = 0; s < NUM_SETS; s++) {
		tiles[s].clear();
		frames[s].clear();
		frameByOffset[s].clear();
		images[s].clear();
		palettes[s].clear();
	}
	rooms.clear();
	statusFont.clear();
	statusFontPresent.clear();
	dayPeriods.clear();
	days.clear();
	parchmentFont.clear();
	for (int f = 0; f < numFloors; f++) heightMaps[f].clear();
	heightMapMirrorClosed.clear();
	return false;
}

bool AssetLoader::load(const std::string &dirIn)
{
	std::string dir = dirIn;
	if (!dir.empty() && dir[dir.size() - 1] != '/') dir += '/';
	loaded = false;
	error.clear();

	for (int s = 0; s < NUM_SETS; s++) {
		const std::string setName = kSetNames[s];
		if (!loadTiles(dir, s, setName)) return false;
		for (size_t k = 0; k < kNumEngineSheets; k++) {
			if (!loadSheet(dir + kSpritesDir + setName + "/", s, kEngineSheets[k])) return false;
		}
		if (!loadPalettes(dir, s, setName)) return false;
		const std::string ui = dir + kUiDir + setName + "/";
		if (!loadImage(ui, s, "status_bar", kStatusBarWidth, kStatusBarHeight)) return false;
		if (!loadImage(ui, s, "day_digits", kDayDigitsWidth, kDayDigitsHeight)) return false;
		if (!loadImage(ui, s, "title", kTitleWidth, kTitleHeight)) return false;
	}
	if (!loadStatusBar(dir) || !loadParchment(dir) || !loadHeights(dir) || !loadRooms(dir)) return false;

	loaded = true;
	return true;
}

bool AssetLoader::readJson(const std::string &path, JsonValue &out)
{
	std::string text, err;
	if (!readText(path, text)) return fail("cannot read " + path);
	if (!JsonParser::parse(text, out, err)) return fail(path + ": " + err);
	return true;
}

bool AssetLoader::readXml(const std::string &path, XmlNode &out)
{
	std::string text, err;
	if (!readText(path, text)) return fail("cannot read " + path);
	if (!XmlParser::parse(text, out, err)) return fail(path + ": " + err);
	return true;
}

bool AssetLoader::readPng(const std::string &path, Image &out)
{
	std::vector<UINT8> file;
	std::string err;
	IndexedPng png;
	if (!readFile(path, file)) return fail("cannot read " + path);
	if (!png.decode(file, err)) return fail(path + ": " + err);
	out.w = png.width;
	out.h = png.height;
	out.px.swap(png.pixels);
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// tiles and sprites
/////////////////////////////////////////////////////////////////////////////

bool AssetLoader::loadTiles(const std::string &dir, int set, const std::string &setName)
{
	const std::string path = dir + kTilesPrefix + setName + kPng;
	Image tileset;
	if (!readPng(path, tileset)) return false;
	if (tileset.w != kTilesetWidth || tileset.h != kTilesetHeight)
		return fail(path + ": expected " + sizeText(kTilesetWidth, kTilesetHeight) + " pixels (" +
		            toString(numTiles) + " tiles of " + sizeText(tileWidth, tileHeight) + ")");

	// store the pixels of each tile together, the layout GeneradorPantallas::dibujaTile reads
	tiles[set].resize(numTiles * kTilePixels);
	for (int n = 0; n < numTiles; n++) {
		int left = n % kTilesetColumns * tileWidth, top = n / kTilesetColumns * tileHeight;
		for (int y = 0; y < tileHeight; y++)
			memcpy(&tiles[set][n * kTilePixels + y * tileWidth], &tileset.px[(top + y) * tileset.w + left], tileWidth);
	}
	return true;
}

bool AssetLoader::loadSheet(const std::string &dir, int set, const std::string &sheet)
{
	const std::string path = dir + sheet + kJson;
	JsonValue json;
	if (!readJson(path, json)) return false;

	const JsonValue *meta = json.get("meta"), *frameList = json.get("frames");
	if (!meta || !frameList || !frameList->isObject()) return fail(path + ": missing meta or frames");
	const JsonValue *imageName = meta->get("image"), *mirror = meta->get("mirrorable");
	if (!imageName || !imageName->isString()) return fail(path + ": missing meta.image");
	bool mirrorable = mirror && mirror->isBool() && mirror->boolean;

	Image image;
	if (!readPng(dir + imageName->string, image)) return false;
	for (size_t i = 0; i < frameList->items.size(); i++) {
		const JsonValue &data = frameList->items[i];
		if (!data.get("source_offset")) continue;	// frames without an offset are not used by the engine
		if (!loadFrame(path, set, frameList->keys[i], data, image, mirrorable)) return false;
	}
	return true;
}

// copies a frame from the image of its sheet
bool AssetLoader::loadFrame(const std::string &path, int set, const std::string &name, const JsonValue &data,
                            const Image &sheet, bool mirrorable)
{
	const std::string where = path + ": frame " + name;
	const JsonValue *rect = data.get("frame");
	if (!rect) return fail(where + " without rectangle");
	if (!rect->get("x") || !rect->get("y") || !rect->get("w") || !rect->get("h")) return fail(where + " incomplete");

	Frame frame;
	int left = rect->get("x")->asInt(), top = rect->get("y")->asInt();
	frame.w = rect->get("w")->asInt();
	frame.h = rect->get("h")->asInt();
	if (left < 0 || top < 0 || frame.w <= 0 || frame.h <= 0 || left + frame.w > sheet.w || top + frame.h > sheet.h)
		return fail(where + " is outside the image");
	if (frame.w % kPixelsPerColumn != 0)
		return fail(where + " must be a multiple of " + toString(kPixelsPerColumn) + " pixels wide");

	frame.px.resize(frame.w * frame.h);
	for (int y = 0; y < frame.h; y++)
		memcpy(&frame.px[y * frame.w], &sheet.px[(top + y) * sheet.w + left], frame.w);
	if (mirrorable) {
		frame.pxFlipped.resize(frame.px.size());
		for (int y = 0; y < frame.h; y++)
			for (int x = 0; x < frame.w; x++)
				frame.pxFlipped[y * frame.w + x] = frame.px[y * frame.w + frame.w - 1 - x];
	}

	int offset = intMember(data, "source_offset", kNoOffset);
	if (!isInRange(offset, flipDistance)) return fail(path + ": bad source_offset for " + name);
	if (frameByOffset[set].count(offset)) return fail(path + ": source_offset of " + name + " used twice");
	FrameRef ref = { (int)frames[set].size(), false };
	frameByOffset[set][offset] = ref;
	if (mirrorable) {
		ref.flipped = true;
		frameByOffset[set][offset + flipDistance] = ref;
	}
	frames[set].push_back(frame);
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// rooms
/////////////////////////////////////////////////////////////////////////////

// loads the rooms listed in rooms/rooms.json
bool AssetLoader::loadRooms(const std::string &dir)
{
	const std::string path = dir + kRoomsDir + kRoomIndexFile;
	JsonValue index;
	if (!readJson(path, index)) return false;
	const JsonValue *list = index.get("rooms");
	if (!list || !list->isArray() || list->items.empty()) return fail(path + ": no rooms");
	for (size_t i = 0; i < list->items.size(); i++) {
		const JsonValue &entry = list->items[i];
		const JsonValue *room = entry.get("room"), *file = entry.get("file"), *variant = entry.get("variant");
		if (!room || !file || !file->isString()) return fail(path + ": entry without room/file");
		int state = MIRROR_CLOSED;
		if (variant && variant->isString()) {
			if (variant->string == "open") state = MIRROR_OPEN;
			else if (variant->string == "trap") state = MIRROR_TRAP;
		}
		if (!loadRoom(dir + kRoomsDir + file->string, roomKey(room->asInt(), state))) return false;
	}
	return true;
}

bool AssetLoader::loadRoom(const std::string &path, int key)
{
	XmlNode map;
	if (!readXml(path, map)) return false;
	if (map.name != "map") return fail(path + ": not a Tiled map");
	if (intAttribute(map, "width", 0) != mapWidth || intAttribute(map, "height", 0) != mapHeight)
		return fail(path + ": map must be " + sizeText(mapWidth, mapHeight) + " cells");

	const XmlNode *tileset = map.child("tileset");
	int firstTileId = tileset ? intAttribute(*tileset, "firstgid", kDefaultFirstTileId) : kDefaultFirstTileId;

	Room room;
	bool haveLevel[levels] = {};
	for (size_t i = 0; i < map.children.size(); i++) {
		const XmlNode &layer = map.children[i];
		int level = depthLevel(layer);
		if (level < 0) continue;
		if (!loadRoomLayer(path, *layer.attribute("name"), layer, firstTileId, level, room)) return false;
		haveLevel[level] = true;
	}
	for (int l = 0; l < levels; l++)
		if (!haveLevel[l]) return fail(path + ": missing layer " + kLayerPrefix + toString(l));

	const std::string *fixes = tiledProperty(map, "vga_fixes");
	if (fixes && !fixes->empty() && !loadRoomFixes(path, *fixes, room)) return false;
	rooms[key] = room;
	return true;
}

// reads the tiles of a depth level, and the depth values of its cells
bool AssetLoader::loadRoomLayer(const std::string &path, const std::string &name, const XmlNode &layer,
                                int firstTileId, int level, Room &room)
{
	const std::string where = path + ": layer " + name;
	const XmlNode *data = layer.child("data");
	const std::string *encoding = data ? data->attribute("encoding") : 0;
	if (!encoding || *encoding != "csv" || data->attribute("compression"))
		return fail(where + " must use CSV encoding (Tiled: Map > Map Properties > Tile Layer Format)");

	std::vector<long> tileIds, profX, profY;
	if (!TextUtils::parseIntList(data->text, kListSeparator, tileIds) || tileIds.size() != kRoomCells)
		return fail(where + " must have " + toString((int)kRoomCells) + " cells");
	const std::string *profXText = tiledProperty(layer, "profX"), *profYText = tiledProperty(layer, "profY");
	if (!profXText || !TextUtils::parseIntList(*profXText, kListSeparator, profX) || profX.size() != kRoomCells ||
	    !profYText || !TextUtils::parseIntList(*profYText, kListSeparator, profY) || profY.size() != kRoomCells)
		return fail(where + " needs profX and profY properties with " + toString((int)kRoomCells) + " values");

	for (size_t cell = 0; cell < kRoomCells; cell++) {
		unsigned long id = (unsigned long)tileIds[cell];
		if (id & kTileFlagsMask) return fail(path + ": flipped or rotated tiles are not supported");
		int tileNumber = id == 0 ? 0 : (int)id - firstTileId;
		if (!isInRange(tileNumber, numTiles)) return fail(path + ": tile out of range in layer " + name);
		size_t x = cell % mapWidth, y = cell / mapWidth;
		room.tile[level][y][x] = (UINT8)tileNumber;
		room.profX[level][y][x] = (UINT8)profX[cell];
		room.profY[level][y][x] = (UINT8)profY[cell];
	}
	return true;
}

// reads the corrections for the VGA graphics: x,y,field,level,value;x,y,...
bool AssetLoader::loadRoomFixes(const std::string &path, const std::string &text, Room &room)
{
	const std::vector<std::string> entries = TextUtils::split(text, kFixSeparator);
	for (size_t i = 0; i < entries.size(); i++) {
		const std::string message = path + ": bad vga_fixes entry " + entries[i];
		const std::vector<std::string> values = TextUtils::split(entries[i], kListSeparator);
		if (values.size() != FIX_ENTRY_SIZE) return fail(message);

		Fix fix;
		fix.x = atoi(values[FIX_ENTRY_X].c_str());
		fix.y = atoi(values[FIX_ENTRY_Y].c_str());
		fix.level = atoi(values[FIX_ENTRY_LEVEL].c_str());
		fix.value = atoi(values[FIX_ENTRY_VALUE].c_str());
		const std::string &field = values[FIX_ENTRY_FIELD];
		if (field == "tile") fix.field = FIX_TILE;
		else if (field == "profX") fix.field = FIX_PROF_X;
		else if (field == "profY") fix.field = FIX_PROF_Y;
		else return fail(message);
		if (!isInRange(fix.x, mapWidth) || !isInRange(fix.y, mapHeight) ||
		    !isInRange(fix.level, levels) || !isInRange(fix.value, kMaxByte + 1)) return fail(message);
		room.fixes.push_back(fix);
	}
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// palettes and user interface
/////////////////////////////////////////////////////////////////////////////

bool AssetLoader::loadImage(const std::string &dir, int set, const std::string &name, int w, int h)
{
	const std::string path = dir + name + kPng;
	Image img;
	if (!readPng(path, img)) return false;
	if (img.w != w || img.h != h) return fail(path + ": expected " + sizeText(w, h) + " pixels");
	images[set][name] = img;
	return true;
}

// the borders of the parchment are the same in all the graphics sets
bool AssetLoader::loadParchmentBorder(const std::string &dir, const std::string &name, int w, int h)
{
	for (int s = 0; s < NUM_SETS; s++)
		if (!loadImage(dir + kUiDir, s, name, w, h)) return false;
	return true;
}

bool AssetLoader::loadPalettes(const std::string &dir, int set, const std::string &setName)
{
	const std::string path = dir + kPalettesPrefix + setName + kJson;
	JsonValue json;
	if (!readJson(path, json)) return false;
	const JsonValue *list = json.get("palettes");
	if (!list) return fail(path + ": no palettes");

	palettes[set].assign(kNumPalettes * kPaletteSize, 0);
	for (int n = kFirstNamedPalette; n < kNumPalettes; n++) {
		const std::string name = kPaletteNames[n];
		const JsonValue *colours = list->get(name);
		if (!colours || !colours->isArray() || colours->items.size() != (size_t)kPaletteColours)
			return fail(path + ": palette " + name + " must have " + toString(kPaletteColours) + " colours");
		for (int i = 0; i < kPaletteColours; i++) {
			const JsonValue &colour = colours->items[i];
			if (!colour.isArray() || colour.items.size() < (size_t)kColourComponents)
				return fail(path + ": bad colour in " + name);
			for (int k = 0; k < kColourComponents; k++)
				palettes[set][n * kPaletteSize + i * kColourComponents + k] = (UINT8)colour.items[k].asInt();
		}
	}
	return true;
}

bool AssetLoader::loadStatusBar(const std::string &dir)
{
	const std::string path = dir + kUiDir + kStatusFile;
	JsonValue status;
	return readJson(path, status) && loadStatusFont(dir, path, status) && loadStatusTexts(path, status);
}

bool AssetLoader::loadStatusFont(const std::string &dir, const std::string &path, const JsonValue &status)
{
	const JsonValue *font = status.get("font");
	const JsonValue *imageName = font ? font->get("image") : 0, *codes = font ? font->get("codes") : 0;
	if (!imageName || !imageName->isString() || !codes || !codes->isArray()) return fail(path + ": bad font");
	int firstCode = intMember(*font, "first_code", kDefaultFirstCode);
	int columns = intMember(*font, "columns", kDefaultFontColumns);
	if (columns <= 0) return fail(path + ": bad font");

	const std::string imagePath = dir + kUiDir + imageName->string;
	Image img;
	if (!readPng(imagePath, img)) return false;
	statusFont.assign(kNumStatusGlyphs * kGlyphHeight, 0);
	statusFontPresent.assign(kNumStatusGlyphs, false);
	for (size_t i = 0; i < codes->items.size(); i++) {
		int code = codes->items[i].asInt(), cell = code - firstCode;
		int left = cell % columns * kGlyphWidth, top = cell / columns * kGlyphHeight;
		if (!isInRange(code, kNumStatusGlyphs) || cell < 0 || left + kGlyphWidth > img.w || top + kGlyphHeight > img.h)
			return fail(imagePath + ": no room for character " + toString(code));
		for (int y = 0; y < kGlyphHeight; y++) {
			UINT8 row = 0;
			for (int x = 0; x < kGlyphWidth; x++)
				if (img.px[(top + y) * img.w + left + x]) row |= kLeftmostPixel >> x;
			statusFont[code * kGlyphHeight + y] = row;
		}
		statusFontPresent[code] = true;
	}
	return true;
}

bool AssetLoader::loadStatusTexts(const std::string &path, const JsonValue &status)
{
	const JsonValue *periods = status.get("day_periods"), *dayList = status.get("days");
	if (!periods || !periods->isArray() || periods->items.size() != kNumDayPeriods)
		return fail(path + ": need " + toString((int)kNumDayPeriods) + " day_periods");
	dayPeriods.clear();
	for (size_t i = 0; i < kNumDayPeriods; i++) {
		const JsonValue &name = periods->items[i];
		if (!name.isString() || name.string.size() != kDayPeriodLength)
			return fail(path + ": each day period name must have " + toString((int)kDayPeriodLength) + " characters");
		dayPeriods.insert(dayPeriods.end(), name.string.begin(), name.string.end());
	}

	if (!dayList || !dayList->isArray() || dayList->items.size() != kNumDays)
		return fail(path + ": need " + toString((int)kNumDays) + " days");
	days.clear();
	for (size_t i = 0; i < kNumDays; i++) {
		if (dayList->items[i].items.size() != kDayDigits)
			return fail(path + ": each day needs " + toString((int)kDayDigits) + " digits");
		appendBytes(dayList->items[i], days);
	}
	return true;
}

bool AssetLoader::loadParchment(const std::string &dir)
{
	if (!loadParchmentBorder(dir, "parchment_top", kParchmentSize, kParchmentBorder)) return false;
	if (!loadParchmentBorder(dir, "parchment_bottom", kParchmentSize, kParchmentBorder)) return false;
	if (!loadParchmentBorder(dir, "parchment_left", kParchmentBorder, kParchmentSize)) return false;
	if (!loadParchmentBorder(dir, "parchment_right", kParchmentBorder, kParchmentSize)) return false;

	const std::string path = dir + kUiDir + kParchmentFontFile;
	JsonValue json;
	if (!readJson(path, json)) return false;
	const JsonValue *glyphs = json.get("glyphs"), *defaultCode = json.get("default_code");
	if (!glyphs || !glyphs->isObject() || !defaultCode) return fail(path + ": missing glyphs or default_code");
	parchmentFont.clear();
	for (size_t i = 0; i < glyphs->items.size(); i++) {
		const std::string &code = glyphs->keys[i];
		std::vector<UINT8> strokes;
		appendBytes(glyphs->items[i], strokes);
		if (strokes.empty() || (strokes.back() & kEndOfGlyph) != kEndOfGlyph)
			return fail(path + ": glyph " + code + " must end with 0xF0 + advance");
		parchmentFont[atoi(code.c_str())] = strokes;
	}
	parchmentDefault = defaultCode->asInt();
	if (!parchmentFont.count(parchmentDefault)) return fail(path + ": default_code has no glyph");
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// heights
/////////////////////////////////////////////////////////////////////////////

bool AssetLoader::loadHeights(const std::string &dir)
{
	const std::string path = dir + kRoomsDir + kHeightsFile;
	JsonValue json;
	if (!readJson(path, json)) return false;
	const JsonValue *floors = json.get("floors"), *mirror = json.get("mirror_wall");
	if (!floors || !floors->isArray() || floors->items.size() != (size_t)numFloors)
		return fail(path + ": need " + toString(numFloors) + " floors");
	for (int f = 0; f < numFloors; f++) {
		heightMaps[f].clear();
		const std::vector<JsonValue> &blocks = floors->items[f].items;
		for (size_t b = 0; b < blocks.size(); b++) {
			size_t size = blocks[b].items.size();
			if (size != kShortBlockSize && size != kLongBlockSize)
				return fail(path + ": blocks have " + toString((int)kShortBlockSize) + " or " +
				            toString((int)kLongBlockSize) + " bytes");
			int type = blocks[b].items[0].asInt();
			if (((type & kHeightLongForm) ? kLongBlockSize : kShortBlockSize) != size)
				return fail(path + ": block size does not match bit 3 of its first byte");
			int kind = type & kHeightKindMask;
			if (kind == 0 || kind > kMaxHeightKind || type == kEndOfHeights) return fail(path + ": bad block kind");
			appendBytes(blocks[b], heightMaps[f]);
		}
	}

	heightMapMirrorClosed = heightMaps[kMirrorFloor];
	const JsonValue *wall = mirror ? mirror->get("block") : 0;
	if (!wall || wall->items.size() != kShortBlockSize) return fail(path + ": missing mirror_wall");
	appendBytes(*wall, heightMapMirrorClosed);
	heightMapMirrorClosed.push_back(kEndOfHeights);
	for (int f = 0; f < numFloors; f++) heightMaps[f].push_back(kEndOfHeights);
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// access to the loaded data
/////////////////////////////////////////////////////////////////////////////

const AssetLoader::Image *AssetLoader::image(int set, const std::string &name) const
{
	if (!loaded || !isInRange(set, NUM_SETS)) return 0;
	std::map<std::string, Image>::const_iterator it = images[set].find(name);
	return it == images[set].end() ? 0 : &it->second;
}

const UINT8 *AssetLoader::palette(int set, int num) const
{
	if (!loaded || !isInRange(set, NUM_SETS) || !isInRange(num, kNumPalettes)) return 0;
	return &palettes[set][num * kPaletteSize];
}

const UINT8 *AssetLoader::statusGlyph(int code) const
{
	if (!loaded || !isInRange(code, kNumStatusGlyphs) || !statusFontPresent[code]) return 0;
	return &statusFont[code * kGlyphHeight];
}

const UINT8 *AssetLoader::dayPeriodName(int moment) const
{
	if (!loaded || !isInRange(moment, (int)kNumDayPeriods)) return 0;
	return &dayPeriods[moment * kDayPeriodLength];
}

const UINT8 *AssetLoader::dayDigits(int day) const
{
	if (!loaded || !isInRange(day - 1, (int)kNumDays)) return 0;
	return &days[(day - 1) * kDayDigits];
}

const UINT8 *AssetLoader::parchmentGlyph(int code) const
{
	if (!loaded) return 0;
	std::map<int, std::vector<UINT8> >::const_iterator it = parchmentFont.find(code);
	if (it == parchmentFont.end()) it = parchmentFont.find(parchmentDefault);
	return &it->second[0];
}

const UINT8 *AssetLoader::heights(int floor, bool mirrorClosed) const
{
	if (!loaded || !isInRange(floor, numFloors)) return 0;
	if (floor == kMirrorFloor && mirrorClosed) return &heightMapMirrorClosed[0];
	return &heightMaps[floor][0];
}

const UINT8 *AssetLoader::tile(int set, int num) const
{
	if (!loaded || !isInRange(set, NUM_SETS) || !isInRange(num, numTiles)) return 0;
	return &tiles[set][num * kTilePixels];
}

bool AssetLoader::frame(int set, int despGfx, const UINT8 *&pixels, int &width, int &height) const
{
	if (!loaded || !isInRange(set, NUM_SETS)) return false;
	std::map<int, FrameRef>::const_iterator it = frameByOffset[set].find(despGfx);
	if (it == frameByOffset[set].end()) return false;
	const Frame &f = frames[set][it->second.index];
	pixels = it->second.flipped ? &f.pxFlipped[0] : &f.px[0];
	width = f.w;
	height = f.h;
	return true;
}

bool AssetLoader::hasRoom(int room) const
{
	return loaded && rooms.count(roomKey(room, MIRROR_CLOSED)) != 0;
}

bool AssetLoader::fillRoom(int roomNum, int mirrorState, bool vgaFixes,
                           GeneradorPantallas::TileInfo buffer[mapHeight][mapWidth]) const
{
	if (!loaded) return false;
	std::map<int, Room>::const_iterator it = rooms.find(roomKey(roomNum, mirrorState));
	if (it == rooms.end()) it = rooms.find(roomKey(roomNum, MIRROR_CLOSED));	// not the room of the mirror
	if (it == rooms.end()) return false;
	const Room &room = it->second;
	for (int y = 0; y < mapHeight; y++)
		for (int x = 0; x < mapWidth; x++)
			for (int l = 0; l < levels; l++) {
				buffer[y][x].tile[l] = room.tile[l][y][x];
				buffer[y][x].profX[l] = room.profX[l][y][x];
				buffer[y][x].profY[l] = room.profY[l][y][x];
			}
	if (vgaFixes) {
		for (size_t i = 0; i < room.fixes.size(); i++) {
			const Fix &fix = room.fixes[i];
			GeneradorPantallas::TileInfo &cell = buffer[fix.y][fix.x];
			UINT8 *field = fix.field == FIX_TILE ? cell.tile : fix.field == FIX_PROF_X ? cell.profX : cell.profY;
			field[fix.level] = (UINT8)fix.value;
		}
	}
	return true;
}
