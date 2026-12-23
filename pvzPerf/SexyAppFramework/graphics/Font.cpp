#include "Font.h"
#include "Image.h"

using namespace Sexy;

_Font::_Font()
{	
	mAscent = 0;
	mAscentPadding = 0;
	mHeight = 0;
	mLineSpacingOffset = 0;
}

_Font::_Font(const _Font& theFont) :
	mAscent(theFont.mAscent),
	mAscentPadding(theFont.mAscentPadding),
	mHeight(theFont.mHeight),
	mLineSpacingOffset(theFont.mLineSpacingOffset)
{
}

_Font::~_Font()
{
}

int _Font::StringWidth(std::string_view)
{
	return 0;
}


int _Font::CharWidth(SexyChar theChar)
{
	return StringWidth(std::string_view(&theChar, 1));
}

int _Font::CharWidthKern(SexyChar theChar, SexyChar)
{
	return CharWidth(theChar);
}

void _Font::DrawString(Graphics*, int, int, std::string_view, const Color&, const Rect&){}

