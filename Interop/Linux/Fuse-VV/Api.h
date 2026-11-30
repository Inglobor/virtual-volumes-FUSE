#pragma once

enum class ApiResult : unsigned int
{
	Success = 0,
	Error = 1,
};

enum class PrintLineEndingFormat : unsigned int
{
	Implicit = 0,
	Unix = 1,
	Windows = 2,
	Mac = 3
};

enum class XAttrFlags: unsigned int
{
	None = 0,
	XATTR_CREATE = 1,
	XATTR_REPLACE = 2
};

enum class IoResult : unsigned int
{
	SUCCESS = 0,
	ENOENT = 2,
	EIO = 5,

	EACCES = 13,
	EEXIST = 17,
	EINVAL = 22,
	ENOTEMPTY = 39,

	// ENOENT = 0,
	EACCESS = 1,
	ENODATA = 61,

	COMPLETES_ASYNCHRONOUSLY = 0xffffffff,
};

enum class T_TimeUpdateMode : unsigned int
{
	UseTs = 0,
	Current = 1,
	Omit = 2
};

struct T_ApiFsoInfo
{
public:
	bool Valid = true;
	unsigned int Flags;
	// unsigned int StNLink;
	unsigned long long ContextTag;
};

// https://elixir.bootlin.com/linux/v4.9.33/source/include/uapi/linux/fs.h#L41
enum class T_RenameMode
{
	None = 0,
	RENAME_NOREPLACE = 1 << 0,
	RENAME_EXCHANGE = 1 << 1,
	RENAME_WHITEOUT = 1 << 2,
};

struct T_ApiTimeInfo
{
public:
	T_TimeUpdateMode Mode; 

	unsigned long long Seconds;
	unsigned long long NanoSeconds;
};

// Stat info used for Fuse's GetAttr
struct T_ApiFsoStatInfo
{
public:
	unsigned int StMode;
	unsigned int StNLink;
	unsigned long long StSize;

	unsigned long long DeviceID;          	/* ID of device containing file */
	unsigned long long INodeNumber;       	/* Inode number */

	unsigned long long OwningUserID;      	/* User ID of owner */
	unsigned long long OwningGroupID;     	/* Group ID of owner */
	// dev_t      st_rdev;     				/* Device ID (if special file) */
	unsigned long long BlockSize;  			/* Block size for filesystem I/O */
	unsigned long long BlockCount;   		/* Number of 512 B blocks allocated */
	T_ApiTimeInfo LastAccessTime;			/* Time of last access */
	T_ApiTimeInfo LastModificationTime;		/* Time of last modification */
	T_ApiTimeInfo LastStatusChangeTime; 	/* Time of last status change */
};

// https://libfuse.github.io/doxygen/fuse-3_817_83_2lib_2fuse__lowlevel_8c_source.html#l00406
struct T_ApiFsoOpenResponse
{
public:
	unsigned long long Handle;

	unsigned int DirectIO;
	unsigned int KeepCache;
	unsigned int CacheReadDir;
	unsigned int NonSeekable;
	unsigned int NoFlush;
	unsigned int ParallelDirectWrites;
};

struct T_ApiFsoCreateResponse
{
public:
	T_ApiFsoOpenResponse Open;
	T_ApiFsoStatInfo Info;
};

struct T_ApiFsoReadResponse
{
public:
	char const * const Buffer;
	unsigned int ActualContentLength;
};

struct T_ApiFsoReadDirResponse
{
public:
	char const * const Buffer;
	unsigned int ActualContentLength;
};

struct T_ApiFsoGetExtendedAttributeResponse
{
public:
	unsigned long long RequestedSize;
	char const * const Buffer;
	unsigned long long ActualAttributeSize;
};

enum class T_ApiFileAccessMode: unsigned int
{
	// Note: the numbers here are octal originaly/in C
	IRWXU = 0x00001C0,    /* RWX mask for owner */
	IRUSR = 0x000100,     /* R for owner */
	IWUSR = 0x000080,    /* W for owner */
	IXUSR = 0x000040,    /* X for owner */

	IRWXG = 0x0000038,    /* RWX mask for group */
	IRGRP = 0x0000020,    /* R for group */
	IWGRP  = 0x0000010,    /* W for group */
	IXGRP = 0x000008,    /* X for group */

	IRWXO = 0x000007,   /* RWX mask for other */
	IROTH = 0x000004,    /* R for other */
	IWOTH = 0x000002,    /* W for other */
	IXOTH = 0x000001,    /* X for other */

	ISUID = 0x000800,    /* set user id on execution */
	ISGID = 0x000400,    /* set group id on execution */
	ISVTX = 0x000200,    /* save swapped text even after use */
};

struct T_StatFsInfo
{
	unsigned long long BlockSize;
	unsigned long long FragmentSize;
	unsigned long long TotalBlocks;
	unsigned long long FreeBlocks;
	unsigned long long FreeBlocksForUnpriviledgedUser;
	unsigned long long TotalInodes;
	unsigned long long FreeInodes;
	unsigned long long FreeInodesForUnpriviledgedUser;
	unsigned long long FileSystemId;
	unsigned long MaximumNameLength;
	unsigned long long MountFlags;
};