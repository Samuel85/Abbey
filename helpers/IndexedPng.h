// IndexedPng.h
//
//	Reader of indexed PNG images (colour type 3) that keeps the palette index of each
//	pixel, which is what the game draws with. Other PNG formats are rejected.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _INDEXED_PNG_H_
#define _INDEXED_PNG_H_

#include <string>
#include <vector>

#include "Types.h"

namespace Abadia {

class IndexedPng
{
// campos
public:
	int width, height;
	std::vector<UINT8> pixels;		// width*height palette indices

// methods
public:
	IndexedPng();

	// decodes the contents of a PNG file; false if it can't be used, and error says why
	bool decode(const std::vector<UINT8> &file, std::string &error);

protected:
	struct Header {
		int bitDepth;
		int colourType;
		int interlace;
	};

	bool readChunks(const std::vector<UINT8> &file, Header &header, std::vector<UINT8> &compressed, std::string &error);
	bool unfilter(const UINT8 *data, int bitDepth, std::string &error);
};

}

#endif	// _INDEXED_PNG_H_
