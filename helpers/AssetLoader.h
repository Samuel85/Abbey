// AssetLoader.h
//
//	Loads the game's graphics and data from assets:
//	  - rooms/room_XX.tmx           rooms as Tiled maps (4 depth levels + depth values)
//	  - rooms/heights.json          height and collision blocks of each floor
//	  - tilesets/abbey_tiles_*.png  the 256 tiles of each graphics set (VGA and CPC)
//	  - sprites/<set>/*.png/.json   sprite sheets of characters, doors and objects
//	  - palettes/palettes_*.json    the palettes of each graphics set
//	  - ui/                         status bar, its font and texts, title screen, parchment
//
//	The engine identifies each sprite frame with a number (Sprite::despGfx,
//	SpriteMonje::despAnimTraje, ...), which is its "source_offset" in the sheets. That
//	number plus flipDistance is the same frame mirrored.
//
//	Loading is all or nothing: if a file is missing or wrong, isLoaded() is false and
//	lastError() says why. The game can't run without these files.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _ASSET_LOADER_H_
#define _ASSET_LOADER_H_

#include <map>
#include <string>
#include <vector>

#include "Types.h"
#include "GeneradorPantallas.h"

namespace Abadia {

class JsonValue;				// definido en JsonValue.h
class XmlNode;					// definido en XmlNode.h

class AssetLoader
{
// constantes
public:
	enum GraphicsSet { VGA = 0, CPC = 1, NUM_SETS = 2 };
	enum MirrorState { MIRROR_CLOSED = 0, MIRROR_OPEN = 1, MIRROR_TRAP = 2, NUM_MIRROR_STATES = 3 };

	static const int tileWidth = 16;
	static const int tileHeight = 8;
	static const int numTiles = 256;
	static const int mapWidth = 16;			// size of a room, in tiles
	static const int mapHeight = 20;
	static const int levels = GeneradorPantallas::nivelesProfTiles;
	static const int numFloors = 3;
	static const int flipDistance = 120305;	// from the number of a frame to the one of its mirrored copy

// methods
public:
	AssetLoader();

	// loads everything from dir (for example "assets"); false if anything failed
	bool load(const std::string &dir);
	bool isLoaded() const { return loaded; }
	const std::string &lastError() const { return error; }

	// pixels (16x8, palette index 0 transparent) of a tile, or 0 if not loaded
	const UINT8 *tile(int set, int num) const;

	// frame identified by despGfx, already mirrored when it is the number of the mirrored
	// copy; palette index 255 is transparent
	bool frame(int set, int despGfx, const UINT8 *&pixels, int &width, int &height) const;

	// fills the tile buffer of GeneradorPantallas with a room; vgaFixes: with the tiles that
	// are corrected for the VGA graphics
	bool fillRoom(int room, int mirrorState, bool vgaFixes,
	              GeneradorPantallas::TileInfo buffer[mapHeight][mapWidth]) const;

	bool hasRoom(int room) const;

	// an image of the user interface ("status_bar", "day_digits", "title", "parchment_top",
	// "parchment_bottom", "parchment_left", "parchment_right"), palette indices
	struct Image {
		int w, h;
		std::vector<UINT8> px;
		Image() : w(0), h(0) {}
	};
	const Image *image(int set, const std::string &name) const;

	// palette number num as Paleta::setGamePalette numbers them (1 parchment, 2 day,
	// 3 night, 4 lamp, 5 intro): 256 entries of r, g, b; 0 for the black palette 0
	const UINT8 *palette(int set, int num) const;

	// status bar font: 8 bytes (one per row, bit 7 = leftmost pixel), or 0 if the code has no glyph
	const UINT8 *statusGlyph(int code) const;
	// name of a moment of the day as the status bar scrolls it (7 character codes)
	const UINT8 *dayPeriodName(int moment) const;
	// the 3 roman digits of a day (1-7): 0 blank, 1 V, 2 I
	const UINT8 *dayDigits(int day) const;

	// parchment font: the strokes of a character (see ui/parchment_font.json)
	const UINT8 *parchmentGlyph(int code) const;

	// height blocks of a floor (0 to numFloors - 1), in the encoding RejillaPantalla reads, ending with 0xff
	const UINT8 *heights(int floor, bool mirrorClosed) const;
	int numFrames(int set) const { return (int)frameByOffset[set].size(); }
	int numRooms() const { return (int)rooms.size(); }

// tipos y campos
protected:
	struct Frame {
		int w, h;
		std::vector<UINT8> px;			// w*h palette indices
		std::vector<UINT8> pxFlipped;	// the same, mirrored in x (only for mirrorable sheets)
	};
	struct FrameRef {
		int index;
		bool flipped;
	};
	enum FixField { FIX_TILE, FIX_PROF_X, FIX_PROF_Y };
	struct Fix {
		int x, y, level, value;
		FixField field;
	};
	struct Room {
		UINT8 tile[levels][mapHeight][mapWidth];
		UINT8 profX[levels][mapHeight][mapWidth];
		UINT8 profY[levels][mapHeight][mapWidth];
		std::vector<Fix> fixes;
	};

	bool loaded;
	std::string error;
	std::vector<UINT8> tiles[NUM_SETS];				// numTiles*tileWidth*tileHeight bytes per set
	std::vector<Frame> frames[NUM_SETS];
	std::map<int, FrameRef> frameByOffset[NUM_SETS];
	std::map<int, Room> rooms;						// key: room*NUM_MIRROR_STATES + mirror state
	std::map<std::string, Image> images[NUM_SETS];
	std::vector<UINT8> palettes[NUM_SETS];			// 6 palettes of 256*3 bytes
	std::vector<UINT8> statusFont;					// 128 glyphs of 8 bytes
	std::vector<bool> statusFontPresent;
	std::vector<UINT8> dayPeriods;					// 7 names of 7 codes
	std::vector<UINT8> days;						// 7 days of 3 digits
	std::map<int, std::vector<UINT8> > parchmentFont;
	int parchmentDefault;
	std::vector<UINT8> heightMaps[numFloors];
	std::vector<UINT8> heightMapMirrorClosed;		// floor 2 with the wall of the closed mirror

	bool fail(const std::string &msg);
	static int roomKey(int room, int mirrorState) { return room * NUM_MIRROR_STATES + mirrorState; }

	// read a file of each format; false (and lastError()) if it can't be read or is not valid
	bool readJson(const std::string &path, JsonValue &out);
	bool readXml(const std::string &path, XmlNode &out);
	bool readPng(const std::string &path, Image &out);

	bool loadTiles(const std::string &dir, int set, const std::string &setName);
	bool loadSheet(const std::string &dir, int set, const std::string &sheet);
	bool loadFrame(const std::string &path, int set, const std::string &name, const JsonValue &data,
	               const Image &sheet, bool mirrorable);
	bool loadRooms(const std::string &dir);
	bool loadRoom(const std::string &path, int key);
	bool loadRoomLayer(const std::string &path, const std::string &name, const XmlNode &layer,
	                   int firstTileId, int level, Room &room);
	bool loadRoomFixes(const std::string &path, const std::string &text, Room &room);
	bool loadImage(const std::string &dir, int set, const std::string &name, int w, int h);
	bool loadParchmentBorder(const std::string &dir, const std::string &name, int w, int h);
	bool loadPalettes(const std::string &dir, int set, const std::string &setName);
	bool loadStatusBar(const std::string &dir);
	bool loadStatusFont(const std::string &dir, const std::string &path, const JsonValue &status);
	bool loadStatusTexts(const std::string &path, const JsonValue &status);
	bool loadParchment(const std::string &dir);
	bool loadHeights(const std::string &dir);
};

}

#endif	// _ASSET_LOADER_H_
