#pragma once
#include <map>
#include <deque>
#include <string>

#include "Common.h"
#include <cstdio>
#include <vector>

#ifdef _WIN32
using PakFileTime = FILETIME;
using PakFindHandle = HANDLE;
using PakFindResult = WIN32_FIND_DATAA;
using PakFileHandle = HANDLE;
#else
struct PakFileTime { unsigned int dwLowDateTime = 0, dwHighDateTime = 0; };
struct PakFindResult {
	unsigned int dwFileAttributes = 0;
	PakFileTime ftCreationTime{}, ftLastAccessTime{}, ftLastWriteTime{};
	unsigned int nFileSizeHigh = 0, nFileSizeLow = 0;
	char cFileName[4096]{};
};
using PakFindHandle = void*;
using PakFileHandle = int;
inline const PakFindHandle INVALID_HANDLE_VALUE = reinterpret_cast<void*>(std::intptr_t(-1));
constexpr unsigned int FILE_ATTRIBUTE_DIRECTORY = 0x10;
#endif
using PakFindResultPtr = PakFindResult*;
static_assert(sizeof(PakFileTime) == 8);

class PakCollection;

// [定义]资源包文件：包含了若干游戏资源的 .pak 文件。例如：main.pak
// [定义]资源文件：资源包文件中的一项具体资源的文件。例如：zombie_falling_1.ogg

// ====================================================================================================
// ★ 一个 PakRecord 实例对应资源包内的一个资源文件的数据，包括文件名，地址，大小等信息
// ====================================================================================================
class PakRecord
{
public:
	PakCollection*			mCollection;			//+0x0：指向该资源文件所在的资源包的 PakCollection
	std::string				mFileName;				//+0x4：资源文件的名称及路径（路径从 .pak 开始），例如 sounds\zombie_falling_1.ogg
	PakFileTime				mFileTime;				//+0x20：八字节型的资源文件的时间戳
	int						mStartPos;				//+0x28：该资源文件在资源包中的位置（即在 mCollection->mDataPtr 中的偏移量）
	int						mSize;					//+0x2C：资源文件的大小，单位为 Byte（字节数）
};

typedef std::map<std::string, PakRecord> PakRecordMap;

// ====================================================================================================
// ★ 一个 PakCollection 实例对应一个 pak 资源包在内存中的映射文件
// ====================================================================================================
class PakCollection
{
public:
	PakFileHandle			mFileHandle;
#ifdef _WIN32
	HANDLE					mMappingHandle;
#else
	size_t					mMappingSize = 0;
#endif
	void*					mDataPtr;				//+0x8：资源包中的所有数据
};

typedef std::deque<PakCollection> PakCollectionList;

struct PFILE
{
	PakRecord*				mRecord;
	int						mPos;
	FILE*					mFP;
};

struct PFindData
{
	PakFindHandle			mWHandle;
	std::string				mLastFind;
	std::string				mFindCriteria;
#ifndef _WIN32
	std::vector<std::string> mLooseFiles;
	size_t mLooseIndex = 0;
#endif
};

namespace Pak
{
    // Import validation owns a separate archive until the staged file is accepted.
    class Archive
    {
        PakCollectionList mPakCollectionList;
        PakRecordMap mPakRecordMap;

    public:
        Archive() = default;
        Archive(const Archive&) = delete;
        Archive& operator=(const Archive&) = delete;
        ~Archive();
        void Reset();
        bool AddPakFile(const std::string& path);
        PFILE* FOpen(const char* path, const char* access);
        const PakRecordMap& Records() const;
    };

    bool Mount(const std::string& path);
    void Reset();
    const PakRecordMap& Records();
}

PFILE* p_fopen(const char* path, const char* access);
int p_fclose(PFILE* file);
int p_fseek(PFILE* file, long offset, int origin);
int p_ftell(PFILE* file);
size_t p_fread(void* data, int size, int count, PFILE* file);
size_t p_fwrite(const void* data, int size, int count, PFILE* file);
int p_fgetc(PFILE* file);
int p_ungetc(int ch, PFILE* file);
char* p_fgets(char* data, int size, PFILE* file);
int p_feof(PFILE* file);
PakFindHandle p_FindFirstFile(const char* pattern, PakFindResultPtr result);
BOOL p_FindNextFile(PakFindHandle handle, PakFindResultPtr result);
BOOL p_FindClose(PakFindHandle handle);
