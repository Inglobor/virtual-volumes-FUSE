#include "Core.h"
#include "VolumeContext.h"
#include "Helpers.h"
#include "Logging.h"

#include <iostream>
#include <string>

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>

int VolumeContext::HandleGetAttr(const char *path, struct stat *stbuf, fuse_file_info *info)
{
	Log(LogLevel::Verbose, "HandleGetAttr (begin): %s: %p: %d (%x), %x", path, info, info == nullptr ? 0 : info->fh, info == nullptr ? 0 : info->fh, info == nullptr ? 0 : info->flags);

	T_ApiFsoStatInfo infox = { 0 };
	T_ApiFsoInfo info2 = { 0 };

	if (info == nullptr)
	{
		info2.Valid = false;
		info2.Flags = 0x12345678;
		info2.ContextTag = 0x9ABCDEF0;
	}
	else
	{
		info2.Valid = true;
		info2.Flags = info->flags;
		info2.ContextTag = info->fh;
	}

	int result = m_Callbacks.getattr(path, &infox, &info2);

	ApiStatToSysStat(infox, *stbuf, m_MountingUserUid, m_MountingUserGid);

	Log(LogLevel::Verbose, "HandleGetAttr (end): '%s': mode: %x, links: %d, size: %d. Result: %d (0x%x); returning negated.", path, stbuf->st_mode, stbuf->st_nlink, stbuf->st_size, result, result);
	
	return -1 * (int) result;
}

int VolumeContext::HandleOpen(const char *path, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleOpen (begin): %s, flags: 0x%x", path, fi->flags);

	T_ApiFsoInfo info = { 0 };

	info.Flags = fi->flags;
	info.Valid = true;

	IoResult result = m_Callbacks.open(path, &info);

	fi->fh = info.ContextTag;

	Log(LogLevel::Verbose, "HandleOpen (end): '%s': handle: %d (0x%x). Result: %d (0x%x); returning negated.", path, fi->fh, fi->fh, result, result);

	return -1 * (int) result;  
}

struct HandleReadDirContext
{
private:
	VolumeContext &m_VolumeContext;

	fuse_fill_dir_t m_FuseFillCallback;
	void *m_Buffer = nullptr;

public:
	HandleReadDirContext(VolumeContext &context, void *buffer, fuse_fill_dir_t fillCallback):
		m_VolumeContext(context),
		m_Buffer(buffer),
		m_FuseFillCallback(fillCallback)
	{
	}

	bool InvokeTryAddEntry(TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset)
	{
		return m_VolumeContext.HandleReadDir_TryAddEntry(m_Buffer, m_FuseFillCallback, name, info, offset);
	}
};

bool HandleReadDir_TryAddEntryProxy(void *context, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset)
{
	HandleReadDirContext *proxyContext = (HandleReadDirContext *) context;

	return proxyContext->InvokeTryAddEntry(name, info, offset);
}

bool VolumeContext::HandleReadDir_TryAddEntry(void *buffer, fuse_fill_dir_t fillCallback, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset)
{
	int result;

	if (info != nullptr)
	{
		struct stat stbuf = { 0 };

		ApiStatToSysStat(*info, stbuf, m_MountingUserUid, m_MountingUserGid);

		result = fillCallback(buffer, name, &stbuf, offset, FUSE_FILL_DIR_PLUS);

		Log(LogLevel::Verbose, "HandleReadDir: adding %s: buffer offset %d, result 0x%x. Mode: %x, links: %d, size: %d", name, offset, result, stbuf.st_mode, stbuf.st_nlink, stbuf.st_size);
	}
	else
	{
		result = fillCallback(buffer, name, nullptr, offset, FUSE_FILL_DIR_PLUS);

		Log(LogLevel::Verbose, "HandleReadDir: adding %s: buffer offset %d, result 0x%x", name, offset, result);
	}

	return (result == 0);
}

int VolumeContext::HandleReadDir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, fuse_readdir_flags flags)
{
	Log(LogLevel::Verbose, "HandleReadDir (begin): %s: offset %d, flags 0x%x", path, offset, flags);

	T_ApiFsoInfo info = { 0 };

	if (fi != nullptr)
	{
		Log(LogLevel::Verbose, "HandleReadDir: handle = %x", fi->fh);

		info.Valid = true;
		info.ContextTag= fi->fh;
	}

	HandleReadDirContext context(*this, buf, filler);
	IoResult result = m_Callbacks.ReadDir(path, &context, HandleReadDir_TryAddEntryProxy, offset, &info);

	Log(LogLevel::Verbose, "HandleReadDir (end): %s: result: 0x%x", path, result);

	return -1 * (int) result;
}

int VolumeContext::HandleRead(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleRead: %s: %x+%x", path, offset, size);

	T_ApiFsoInfo info;

	info.Valid = true;
	info.Flags = fi->flags;
	info.ContextTag = fi->fh;

	int result = m_Callbacks.Read(path, buf, size, offset, &info);

	Log(LogLevel::Verbose, "HandleRead: %s: %x+%x: result: %d (0x%x)", path, offset, size, result, result);

	return result;
}

int VolumeContext::HandleChmod(const char *path, mode_t mode, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleChmod: %s: %x", path, mode);

	T_ApiFsoInfo info = { 0 };

	if (fi != nullptr)
	{
		Log(LogLevel::Verbose, "HandleChmod: fi is non-null: %p", fi);
		Log(LogLevel::Verbose, "HandleChmod: fh: %x", fi->fh);

		info.Valid = true;
		info.ContextTag= fi->fh;
	}

	IoResult result = m_Callbacks.Chmod(path, (T_ApiFileAccessMode) mode, &info);

	Log(LogLevel::Verbose, "Native: HandleChmod result: %x", result);

	return -1 * (int) result;
}

int VolumeContext::HandleWrite(const char *path, const char *buffer, size_t size, off_t offset, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleWrite: %s: %x+%x (flags: 0x%x)", path, offset, size, fi->flags);

	T_ApiFsoInfo info;

	info.Valid = true;
	info.Flags = fi->flags;
	info.ContextTag = fi->fh;

	int result = m_Callbacks.Write(path, buffer, size, offset, &info);

	Log(LogLevel::Verbose, "HandleWrite: %s: (result) %d bytes, returning as-is", path, result);

	return result;
}

int VolumeContext::HandleCreate(const char *path, mode_t mode, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleCreate: %s, mode '%x'", path, mode);

	T_ApiFsoInfo info = { 0 };

	// info.Flags = fi->flags;
	info.Valid = true;

	IoResult result = m_Callbacks.Create(path, (T_ApiFileAccessMode) mode, &info);

	fi->fh = info.ContextTag;

	Log(LogLevel::Verbose, "HandleCreate (end): '%s': handle: %d (0x%x). Result: %d (0x%x); returning negated.", path, fi->fh, fi->fh, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleTruncate(const char *path, off_t truncationOffset, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleTruncate: %s, offset '%x'", path, truncationOffset);

	T_ApiFsoInfo info = { 0 };

	if (fi != nullptr)
	{
		Log(LogLevel::Verbose, "HandleTruncate: fi is non-null: %p", fi);
		Log(LogLevel::Verbose, "HandleTruncate: fh: %x", fi->fh);

		info.Valid = true;
		info.ContextTag= fi->fh;
	}

	Log(LogLevel::Verbose, "HandleTruncate: invoking..");

	IoResult result = m_Callbacks.Truncate(path, (size_t) truncationOffset, &info);

	return -1 * (int) result;
}

int VolumeContext::HandleMkDir(const char *path, mode_t mode)
{
	Log(LogLevel::Verbose, "Native: FuseCallback_MkDir: %s, mode '%x'", path, mode);

	T_ApiFsoInfo info = { 0 };

	info.Valid = true;

	IoResult result = m_Callbacks.MkDir(path, (T_ApiFileAccessMode) mode);

	return -1 * (int) result;
}

int VolumeContext::HandleUnlink(const char *path)
{
	T_ApiFsoInfo info = { 0 };

	info.Valid = true;

	IoResult result = m_Callbacks.Unlink(path);

	Log(LogLevel::Verbose, "HandleUnlink: %s: result: %d (0x%x); returning negated", path, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleRelease(const char *path, struct fuse_file_info *fi)
{
	T_ApiFsoInfo info;

	info.Valid = true;
	info.ContextTag = fi->fh;

	IoResult result = m_Callbacks.Release(path, &info);

	Log(LogLevel::Verbose, "HandleRelease: %s, handle %d (0x%x), result %d (0x%x), returning negated", path, fi->fh, fi->fh, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleUTimeNs(const char *path, const struct timespec tv[2], struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "Native: FuseCallback_UTimeNs: %s", path);

	T_ApiFsoInfo info = { 0 };

	if (fi != nullptr)
	{
		Log(LogLevel::Verbose, "Native: FuseCallback_UTimeNs: fi is non-null: %p", fi);
		Log(LogLevel::Verbose, "Native: FuseCallback_UTimeNs: fh: %x", fi->fh);

		info.Valid = true;
		info.ContextTag= fi->fh;
	}

	T_ApiTimeInfo times[2];

	if (tv[0].tv_nsec == UTIME_NOW)
	{
		times[0].Mode = T_TimeUpdateMode::Current;
	}
	else if (tv[0].tv_nsec == UTIME_OMIT)
	{
		times[0].Mode = T_TimeUpdateMode::Omit;
	}
	else
	{
		times[0].Mode = T_TimeUpdateMode::UseTs;
		times[0].Seconds = tv[0].tv_sec; 
		times[0].NanoSeconds = tv[0].tv_nsec; 
	}

	if (tv[1].tv_nsec == UTIME_NOW)
	{
		times[1].Mode = T_TimeUpdateMode::Current;
	}
	else if (tv[1].tv_nsec == UTIME_OMIT)
	{
		times[1].Mode = T_TimeUpdateMode::Omit;
	}
	else
	{
		times[1].Mode = T_TimeUpdateMode::UseTs;
		times[1].Seconds = tv[1].tv_sec; 
		times[1].NanoSeconds = tv[1].tv_nsec; 
	}

	IoResult result = m_Callbacks.UTimeNs(path, &times[0], &times[1], &info);

	return -1 * (int) result;
}

int VolumeContext::HandleRename(const char *path, const char *newPath, unsigned int flags)
{
	Log(LogLevel::Verbose, "Native: FuseCallback_Rename: %s -> %s, flags '%x'", path, newPath, flags);

	IoResult result = m_Callbacks.Rename(path, newPath, (T_RenameMode) flags);

	return -1 * (int) result;
}

int VolumeContext::HandleRmDir(const char *path)
{
	Log(LogLevel::Verbose, "Native: FuseCallback_RmDir: %s", path);

	T_ApiFsoInfo info = { 0 };

	info.Valid = true;

	IoResult result = m_Callbacks.RmDir(path);

	return -1 * (int) result;
}

int VolumeContext::HandleOpenDir(const char *path, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "Native: HandleOpenDir: %s, flags '%x'", path, fi->flags);

	T_ApiFsoInfo info = { 0 };

	info.Flags = fi->flags;
	info.Valid = true;

	IoResult result = m_Callbacks.OpenDir(path, &info);

	fi->fh = info.ContextTag;

	Log(LogLevel::Verbose, "HandleOpenDir (end): '%s': handle: %d (0x%x). Result: %d (0x%x); returning negated.", path, fi->fh, fi->fh, result, result);

	return -1 * (int) result;  	
}

int VolumeContext::HandleReadLink(const char *path, char *buffer, size_t size)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleReadLink: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleMkNod(const char *path, mode_t mode, dev_t type)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleMkNod: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleSymLink(const char *path, const char *targetPath)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleSymLink: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleLink(const char *path, const char *targetPath)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleLink: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleChown(const char *path, uid_t uid, gid_t gid, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleChown (begin): %s", path);

	T_ApiFsoInfo info = { 0 };

	if (fi != nullptr)
	{
		Log(LogLevel::Verbose, "HandleChown: fi is non-null: %p", fi);
		Log(LogLevel::Verbose, "HandleChown: fh: %x", fi->fh);

		info.Valid = true;
		info.ContextTag= fi->fh;
	}

	IoResult result = m_Callbacks.ChangeOwner(path, uid, gid, &info);

	Log(LogLevel::Verbose, "HandleChown (end): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleStatFS(const char *path, struct statvfs *stats)
{
	Log(LogLevel::Verbose, "HandleStatFS (begin): %s", path);

	// TODO: I ignore the path itself
	T_StatFsInfo info = { 0 };
	IoResult result = m_Callbacks.GetFileSystemStats(&info);

	Log(LogLevel::Verbose, "HandleStatFS (end): io result %d (0x%x)", result, result);

	if (result != IoResult::SUCCESS)
	{
		return -1 * (int) result;
	}

	StatFsInfoToStatVfs(info, stats);

	return -1 * (int) result;
}

int VolumeContext::HandleFlush(const char *path, struct fuse_file_info *fi)
{
	// Explicit flush is not supported
	IoResult result = (IoResult) 0;

	Log(LogLevel::Verbose, "HandleFlush (no op): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleFSync(const char *path, int something, struct fuse_file_info *fi)
{
	IoResult result = (IoResult) 0;

	Log(LogLevel::Verbose, "HandleFSync (no-op): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleSetXAttr(const char *path, const char *name, const char *buffer, size_t bufferSize, int flags)
{
	Log(LogLevel::Verbose, "HandleSetXAttr (begin): %s:%s", path, name);

	IoResult result = m_Callbacks.SetExtendedAttributeValue(path, name, buffer, bufferSize, (XAttrFlags) flags);

	Log(LogLevel::Verbose, "HandleSetXAttr (end): %s: io result %d (0x%x)", path, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleGetXAttr(const char *path, const char *name, char *buffer, size_t bufferLength)
{
	Log(LogLevel::Verbose, "HandleGetXAttr (begin): '%s': '%s'", path, name);

	size_t actualNecessaryLength = 0;
	IoResult result = m_Callbacks.GetExtendedAttributeValue(path, name, buffer, bufferLength, &actualNecessaryLength);

	Log(LogLevel::Verbose, "HandleGetXAttr (end): %s: actual length %d, io result %d (0x%x)", path, actualNecessaryLength, result, result);

	if (result != IoResult::SUCCESS)
	{
		return -1 * (int) result;
	}
	else
	{
		Log(LogLevel::Verbose, "HandleGetXAttr (end): %s: actual length %d, io result %d (0x%x)", path, actualNecessaryLength, result, result);

		return (int) actualNecessaryLength;
	}
}

int VolumeContext::HandleListXAttr(const char *path, char *buffer, size_t bufferLength)
{
	Log(LogLevel::Verbose, "HandleListXAttr (begin): '%s', buffer length '%d'", path, bufferLength);

	size_t actualNecessaryLength = 0;
	IoResult result = m_Callbacks.GetExtendedAttributeNames(path, buffer, bufferLength, &actualNecessaryLength);

	Log(LogLevel::Verbose, "HandleListXAttr (end): %s: actual length %d, io result %d (0x%x)", path, actualNecessaryLength, result, result);

	if (result != IoResult::SUCCESS)
	{
		return -1 * (int) result;
	}
	else
	{
		return (int) actualNecessaryLength;
	}
}

int VolumeContext::HandleRemoveXAttr(const char *path, const char *name)
{
	Log(LogLevel::Verbose, "HandleRemoveXAttr (begin): %s:%s", path, name);

	IoResult result = m_Callbacks.RemoveExtendedAttribute(path, name);

	Log(LogLevel::Verbose, "HandleRemoveXAttr (end): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleReleaseDir(const char *path, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleReleaseDir (begin): %s, handle %d (0x%x)", path, fi->fh, fi->fh);

	T_ApiFsoInfo info;

	info.Valid = true;
	info.ContextTag = fi->fh;

	IoResult result = m_Callbacks.Release(path, &info);

	Log(LogLevel::Verbose, "HandleReleaseDir: %s, handle %d (0x%x), result %d (0x%x), returning negated", path, fi->fh, fi->fh, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleAccess(const char *path, int mode)
{
	Log(LogLevel::Verbose, "HandleAccess (begin): %s, mode %d (0x%x)", path, mode, mode);

	IoResult result = m_Callbacks.Access(path, mode);

	Log(LogLevel::Verbose, "HandleAccess: %s, mode %d (0x%x), result %d (0x%x), returning negated", path, mode, mode, result, result);

	return -1 * (int) result;
}

int VolumeContext::HandleFSyncDir(const char *path, int something, struct fuse_file_info *fi)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleFSyncDir: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

void *VolumeContext::HandleInit(struct fuse_conn_info *conn, struct fuse_config *cfg)
{
	Log(LogLevel::Verbose, "HandleInit: FUSE '%d' (%s)", fuse_version(), fuse_pkgversion());

#if defined(OS_OSX) 
	Log(LogLevel::Error, "HandleInit (no-op): Max write '%d' Max read '%d' Max background: '%d' Congrestion threshold: '%d' Request timeout: '%d' seconds, Use ino: %d", conn->max_write, conn->max_read, conn->max_background, conn->congestion_threshold, conn->request_timeout, cfg->use_ino);
#else
	Log(LogLevel::Error, "HandleInit (no-op): Max write '%d' Max read '%d' Max background: '%d' Congrestion threshold: '%d' , Use ino: %d", conn->max_write, conn->max_read, conn->max_background, conn->congestion_threshold, cfg->use_ino);
#endif

#if defined(OS_OSX)
	// TODO Figure out where to get this to match kernel limit
	conn->max_write = 33554432;

	// TODO This does nothing
	conn->request_timeout = 3;

	// Not handling interrupt requests at all ("at the moment")
	conn->no_interrupt = 1;
#endif

	// This is necessary for kernel to honor inode IDs supplied by volume
	cfg->use_ino = 1;

	return this;
}

int VolumeContext::HandleDestroy(void *private_data)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleDestroy: %d (0x%x)", result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleLock(const char *path, struct fuse_file_info *fi, int cmd, struct flock *lck)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleLock: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleBMap(const char *path, size_t blocksize, uint64_t *idx)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleBMap: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleIoCtl(const char *path, int cmd, void *arg, struct fuse_file_info *fi, unsigned int flags, void *data)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleIoCtl: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandlePoll(const char *path, struct fuse_file_info *fi, struct fuse_pollhandle *ph, unsigned *reventsp)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandlePoll: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

// Code taken from `https://github.com/libfuse/libfuse/blob/master/example/passthrough_fh.c`
int VolumeContext::HandleWriteBuf(const char *path, struct fuse_bufvec *buf, off_t off, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleWriteBuf (begin): %s", path);

	struct fuse_bufvec dst = FUSE_BUFVEC_INIT(fuse_buf_size(buf));

	(void) path;

	dst.buf[0].flags = (fuse_buf_flags) (FUSE_BUF_IS_FD | FUSE_BUF_FD_SEEK);
	dst.buf[0].fd = fi->fh;
	dst.buf[0].pos = off;

	ssize_t result = fuse_buf_copy(&dst, buf, FUSE_BUF_SPLICE_NONBLOCK);

	Log(LogLevel::Verbose, "HandleWriteBuf (end): %s: %d (0x%x)", path, result, result);

	return result;
}

// Code taken from `https://github.com/libfuse/libfuse/blob/master/example/passthrough_fh.c`
int VolumeContext::HandleReadBuf(const char *path, struct fuse_bufvec **bufp, size_t size, off_t off, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleReadBuf (begin): %s", path);

	struct fuse_bufvec *src = nullptr;

	(void) path;

	src = (struct fuse_bufvec *) malloc(sizeof(struct fuse_bufvec));

	if (src == NULL)
	{
		return -ENOMEM;
	}

	*src = FUSE_BUFVEC_INIT(size);

	src->buf[0].flags = (fuse_buf_flags) (FUSE_BUF_IS_FD | FUSE_BUF_FD_SEEK);
	src->buf[0].fd = fi->fh;
	src->buf[0].pos = off;

	*bufp = src;

	IoResult result = (IoResult) 0;

	Log(LogLevel::Verbose, "HandleReadBuf (end): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleFLock(const char *path, struct fuse_file_info *fi, int op)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleFLock: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

int VolumeContext::HandleFAllocate(const char *path, int off0, off_t off1, off_t off2, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "HandleAllocate (begin): %s %lld %lld %lld", path, off0, off1, off2);

	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Verbose, "HandleAllocate (end): %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}

ssize_t VolumeContext::HandleCopyFileRange(const char *path_in, struct fuse_file_info *fi_in, off_t offset_in, const char *path_out, struct fuse_file_info *fi_out, off_t offset_out, size_t size, int flags)
{
	Log(LogLevel::Verbose, "HandleCopyFileRange (begin): %s:%x+%x -> %s:%x+%x (%x, %x); %x", path_in, offset_in, size, path_out, offset_out, size, fi_in ? fi_in->fh : 0, fi_out ? fi_out->fh : 0, flags);

	IoResult result = (IoResult) ENOTSUP;

	if ((fi_in == nullptr) || (fi_out == nullptr))
	{
		Log(LogLevel::Warning, "HandleCopyFileRange: unsupported case: file descriptor(s) invalid");

		return -1 * (ssize_t) result;
	}

	T_ApiFsoInfo sourceFileInfo = { 0 }, targetFileInfo = { 0 };

	sourceFileInfo.Valid = true;
	sourceFileInfo.ContextTag= fi_in->fh;
	targetFileInfo.Valid = true;
	targetFileInfo.ContextTag= fi_out->fh;

	size_t bytesWritten = 0;

	result = m_Callbacks.CopyFileRange(&sourceFileInfo, offset_in, &targetFileInfo, offset_out, size, flags, &bytesWritten);

	Log(LogLevel::Verbose, "HandleCopyFileRange (end): %s: %d (0x%x), %x", path_in, result, result, bytesWritten);

	if (result != IoResult::SUCCESS)
	{
		return -1 * (ssize_t) result;
	}

	return (ssize_t) bytesWritten;  
}

int VolumeContext::HandleSeek(const char *path, off_t off, int whence, struct fuse_file_info *fi)
{
	IoResult result = (IoResult) ENOTSUP;

	Log(LogLevel::Warning, "[NOT SUPPORTED] HandleSeek: %s: %d (0x%x)", path, result, result);

	return -1 * (int) result;  
}
