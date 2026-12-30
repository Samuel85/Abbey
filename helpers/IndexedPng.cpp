// IndexedPng.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include <cstdlib>
#include <cstring>

#include "IndexedPng.h"

// only the zlib decoder of stb_image is used (kept static so that it can't clash
// with another copy of stb_image, for example inside SDL2_image on Android)
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

using namespace Abadia;

namespace {

const UINT8 kSignature[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };

// a chunk: length (4 bytes), type (4 bytes), data, CRC (4 bytes)
const size_t kChunkTypeOffset = 4;
const size_t kChunkTypeSize = 4;
const size_t kChunkDataOffset = 8;
const size_t kChunkOverhead = 12;
const char *const kHeaderChunk = "IHDR";
const char *const kDataChunk = "IDAT";
const char *const kEndChunk = "IEND";

// contents of the IHDR chunk
const size_t kHeaderSize = 13;
const size_t kHeaderWidthOffset = 0;
const size_t kHeaderHeightOffset = 4;
const size_t kHeaderBitDepthOffset = 8;
const size_t kHeaderColourTypeOffset = 9;
const size_t kHeaderInterlaceOffset = 12;

const int kColourTypeIndexed = 3;
const int kNotInterlaced = 0;
const int kBitsPerByte = 8;

// each row starts with a byte that says how it was filtered
const int kFilterByteSize = 1;
enum Filter { FILTER_NONE = 0, FILTER_SUB = 1, FILTER_UP = 2, FILTER_AVERAGE = 3, FILTER_PAETH = 4 };

UINT32 readBigEndian32(const UINT8 *p)
{
	return ((UINT32)p[0] << 24) | ((UINT32)p[1] << 16) | ((UINT32)p[2] << 8) | p[3];
}

bool isChunk(const UINT8 *type, const char *name)
{
	return memcmp(type, name, kChunkTypeSize) == 0;
}

bool isValidBitDepth(int depth)
{
	return depth == 1 || depth == 2 || depth == 4 || depth == 8;
}

// Paeth predictor of the PNG specification: the neighbour closest to left + up - upLeft
int paeth(int left, int up, int upLeft)
{
	int estimate = left + up - upLeft;
	int distLeft = abs(estimate - left), distUp = abs(estimate - up), distUpLeft = abs(estimate - upLeft);
	if (distLeft <= distUp && distLeft <= distUpLeft) return left;
	return distUp <= distUpLeft ? up : upLeft;
}

}	// namespace

IndexedPng::IndexedPng() : width(0), height(0)
{
}

bool IndexedPng::decode(const std::vector<UINT8> &file, std::string &error)
{
	width = height = 0;
	pixels.clear();

	Header header = { 0, -1, kNotInterlaced };
	std::vector<UINT8> compressed;
	if (!readChunks(file, header, compressed, error)) return false;
	if (header.colourType != kColourTypeIndexed) {
		error = "PNG must be indexed (palette) so that the pixels keep the game's palette indices";
		return false;
	}
	if (header.interlace != kNotInterlaced || !isValidBitDepth(header.bitDepth) || width <= 0 || height <= 0) {
		error = "unsupported PNG format (interlaced or unusual bit depth)";
		return false;
	}

	int rawSize = 0;
	const char *source = (const char *)(compressed.empty() ? 0 : &compressed[0]);
	char *raw = stbi_zlib_decode_malloc(source, (int)compressed.size(), &rawSize);
	if (!raw) {
		error = "PNG data could not be decompressed";
		return false;
	}
	int rowBytes = (width * header.bitDepth + kBitsPerByte - 1) / kBitsPerByte;
	bool ok = rawSize >= (rowBytes + kFilterByteSize) * height;
	if (ok) ok = unfilter((const UINT8 *)raw, header.bitDepth, error);
	else error = "PNG data too short";
	free(raw);
	return ok;
}

// gets the size and format of the image, and its compressed data
bool IndexedPng::readChunks(const std::vector<UINT8> &file, Header &header, std::vector<UINT8> &compressed, std::string &error)
{
	if (file.size() < sizeof(kSignature) || memcmp(&file[0], kSignature, sizeof(kSignature)) != 0) {
		error = "not a PNG file";
		return false;
	}
	for (size_t pos = sizeof(kSignature); pos + kChunkOverhead <= file.size(); ) {
		UINT32 length = readBigEndian32(&file[pos]);
		if (length > file.size() - pos - kChunkOverhead) {
			error = "truncated PNG";
			return false;
		}
		const UINT8 *type = &file[pos + kChunkTypeOffset];
		const UINT8 *data = &file[pos + kChunkDataOffset];
		if (isChunk(type, kHeaderChunk) && length >= kHeaderSize) {
			width = (int)readBigEndian32(data + kHeaderWidthOffset);
			height = (int)readBigEndian32(data + kHeaderHeightOffset);
			header.bitDepth = data[kHeaderBitDepthOffset];
			header.colourType = data[kHeaderColourTypeOffset];
			header.interlace = data[kHeaderInterlaceOffset];
		} else if (isChunk(type, kDataChunk)) {
			compressed.insert(compressed.end(), data, data + length);
		} else if (isChunk(type, kEndChunk)) {
			break;
		}
		pos += kChunkOverhead + length;
	}
	return true;
}

// undoes the filter of each row and writes one palette index per pixel
bool IndexedPng::unfilter(const UINT8 *data, int bitDepth, std::string &error)
{
	const int rowBytes = (width * bitDepth + kBitsPerByte - 1) / kBitsPerByte;
	const int indexMask = (1 << bitDepth) - 1;
	std::vector<UINT8> previous(rowBytes, 0), current(rowBytes);
	pixels.assign((size_t)width * height, 0);

	for (int y = 0; y < height; y++) {
		int filter = *data++;
		for (int i = 0; i < rowBytes; i++) {
			// an indexed pixel never takes more than a byte: its left neighbour is the byte before
			int left = i > 0 ? current[i - 1] : 0, up = previous[i], upLeft = i > 0 ? previous[i - 1] : 0;
			int value = data[i];
			switch (filter) {
				case FILTER_NONE: break;
				case FILTER_SUB: value += left; break;
				case FILTER_UP: value += up; break;
				case FILTER_AVERAGE: value += (left + up) / 2; break;
				case FILTER_PAETH: value += paeth(left, up, upLeft); break;
				default: error = "invalid PNG filter"; return false;
			}
			current[i] = (UINT8)value;
		}
		data += rowBytes;
		for (int x = 0; x < width; x++) {
			int bit = x * bitDepth;
			int shift = kBitsPerByte - bitDepth - bit % kBitsPerByte;
			pixels[(size_t)y * width + x] = (UINT8)((current[bit / kBitsPerByte] >> shift) & indexMask);
		}
		previous.swap(current);
	}
	return true;
}
