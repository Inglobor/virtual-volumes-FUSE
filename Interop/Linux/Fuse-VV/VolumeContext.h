#pragma once

#include "Api.h"
#include "Core.h"
#include "Platform.h"

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

struct ReadDirFillerProxyContext;

// Volume-specific mount information and binding interface.
class VolumeContext
{
public:
	void Initialize(FuseFlags flags, unsigned int uid, unsigned int gid);
	ApiResult ConfigureLogger(T_ModuleApi_LoggerCallback loggerCallback, LogLevel level);
	ApiResult BindApi(char const * const mountPath, T_Fuse_Api *callbacks);
	ApiResult PumpEvents();
	ApiResult TerminateEventPump();
	ApiResult Unmount();
	void Finalize();

private:
	T_Fuse_Api m_Callbacks = { 0 };

	struct fuse *m_Fuse = nullptr;

	T_ModuleApi_LoggerCallback m_Logger = nullptr;
	LogLevel m_MinimumLoggingLevel = LogLevel::Info;

	/// @brief Flags configuring Fuse-level behavior (debug trace, feature usage).
	FuseFlags m_FuseFlags = FuseFlags::None;

public:
	uid_t m_MountingUserUid = 0;
	gid_t m_MountingUserGid = 0;
	
public:
	int HandleGetAttr(const char *path, struct stat *stbuf, fuse_file_info *info);
	int HandleOpen(const char *path, struct fuse_file_info *info);
	int HandleReadDir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, fuse_readdir_flags flags);
	int HandleRead(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi);
	int HandleChmod(const char *path, mode_t mode, struct fuse_file_info *fi);
	int HandleWrite(const char *path, const char *buffer, size_t size, off_t offset, struct fuse_file_info *fi);
	int HandleCreate(const char *path, mode_t mode, struct fuse_file_info *fi);
	int HandleTruncate(const char *path, off_t truncationOffset, struct fuse_file_info *fi);
	int HandleMkDir(const char *path, mode_t mode);
	int HandleUnlink(const char *path);
	int HandleRelease(const char *path, struct fuse_file_info *fi);
	int HandleUTimeNs(const char *path, const struct timespec tv[2], struct fuse_file_info *fi);
	int HandleRename(const char *path, const char *newPath, unsigned int flags);
	int HandleRmDir(const char *path);
	int HandleOpenDir(const char *path, struct fuse_file_info *fi);

	int HandleReadLink(const char *path, char *buffer, size_t size);
	int HandleMkNod(const char *path, mode_t mode, dev_t type);
	int HandleSymLink(const char *path, const char *targetPath);
	int HandleLink(const char *path, const char *targetPath);
	int HandleChown(const char *path, uid_t uid, gid_t gid, struct fuse_file_info *fi);
	int HandleStatFS(const char *path, struct statvfs *stats);
	int HandleFlush(const char *path, struct fuse_file_info *fi);
	int HandleFSync(const char *path, int something, struct fuse_file_info *fi);
	int HandleSetXAttr(const char *path, const char *name, const char *buffer, size_t size, int something);
	int HandleGetXAttr(const char *path, const char *name, char *buffer, size_t size);
	int HandleListXAttr(const char *path, char *names, size_t size);
	int HandleRemoveXAttr(const char *path, const char *name);
	int HandleReleaseDir(const char *path, struct fuse_file_info *fi);
	int HandleFSyncDir(const char *path, int something, struct fuse_file_info *fi);
	void *HandleInit(struct fuse_conn_info *conn, struct fuse_config *cfg);
	int HandleDestroy(void *private_data);
	int HandleAccess(const char *path, int something);
	int HandleLock(const char *path, struct fuse_file_info *fi, int cmd, struct flock *lck);
	int HandleBMap(const char *path, size_t blocksize, uint64_t *idx);
	int HandleIoCtl(const char *path, int cmd, void *arg, struct fuse_file_info *fi, unsigned int flags, void *data);
	int HandlePoll(const char *path, struct fuse_file_info *fi, struct fuse_pollhandle *ph, unsigned *reventsp);
	int HandleWriteBuf(const char *path, struct fuse_bufvec *buf, off_t off, struct fuse_file_info *fi);
	int HandleReadBuf(const char *path, struct fuse_bufvec **bufp, size_t size, off_t off, struct fuse_file_info *fi);
	int HandleFLock(const char *path, struct fuse_file_info *fi, int op);
	int HandleFAllocate(const char *path, int off0, off_t off1, off_t off2, struct fuse_file_info *fi);
	ssize_t HandleCopyFileRange(const char *path_in, struct fuse_file_info *fi_in, off_t offset_in, const char *path_out, struct fuse_file_info *fi_out, off_t offset_out, size_t size, int flags);
	int HandleSeek(const char *path, off_t off, int whence, struct fuse_file_info *fi);

protected:
	void Log(LogLevel level, const char * format, ...);

public:
	bool HandleReadDir_TryAddEntry(void *buffer, fuse_fill_dir_t fillCallback, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset);
};

VolumeContext *CreateContext();
void DestroyContext(THANDLE_TYPE &handle);
VolumeContext *GetContext(THANDLE_TYPE &handle);
