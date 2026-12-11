// Static methods used to route Fuse callbacks to respective VolumeContext the callback pertains to. 

#include "VolumeContext.h"
#include "LowLevelVolumeContext.h"
#include "Logging.h"

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>
#include <errno.h>

int FuseCallback_Static_VC_GetAttr(const char *path, struct stat *stbuf, fuse_file_info *info)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_GetAttr: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleGetAttr(path, stbuf, info);
}

int FuseCallback_Static_VC_ReadLink(const char *path, char *buffer, size_t size)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_ReadLink: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleReadLink(path, buffer, size);
}

int FuseCallback_Static_VC_MkNod(const char *path, mode_t mode, dev_t type)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_MkNod: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleMkNod(path, mode, type);
}

int FuseCallback_Static_VC_MkDir(const char *path, mode_t mode)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_MkDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleMkDir(path, mode);
}

int FuseCallback_Static_VC_Unlink(const char *path)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Unlink: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleUnlink(path);
}

int FuseCallback_Static_VC_RmDir(const char *path)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_RmDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleRmDir(path);
}

int FuseCallback_Static_VC_SymLink(const char *path, const char *targetPath)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_SymLink: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleSymLink(path, targetPath);
}

int FuseCallback_Static_VC_Rename(const char *path, const char *newPath, unsigned int flags)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Rename: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleRename(path, newPath, flags);
}

int FuseCallback_Static_VC_Link(const char *path, const char *targetPath)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Link: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleLink(path, targetPath);
}

int FuseCallback_Static_VC_Chmod(const char *path, mode_t mode, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Chmod: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleChmod(path, mode, fi);
}

int FuseCallback_Static_VC_Chown(const char *path, uid_t uid, gid_t gid, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Chown: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleChown(path, uid, gid, fi);
}

int FuseCallback_Static_VC_Truncate(const char *path, off_t truncationOffset, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Truncate: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleTruncate(path, truncationOffset, fi);
}

int FuseCallback_Static_VC_Open(const char *path, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Open: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleOpen(path, fi);
}

int FuseCallback_Static_VC_Read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Read: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleRead(path, buf, size, offset, fi);
}

int FuseCallback_Static_VC_Write(const char *path, const char *buffer, size_t size, off_t offset, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Write: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleWrite(path, buffer, size, offset, fi);
}

int FuseCallback_Static_VC_StatFS(const char *path, struct statvfs *stats)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_StatFS: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleStatFS(path, stats);
}

int FuseCallback_Static_VC_Flush(const char *path, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Flush: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleFlush(path, fi);
}

int FuseCallback_Static_VC_Release(const char *path, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Release: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleRelease(path, fi);
}

int FuseCallback_Static_VC_FSync(const char *path, int something, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_FSync: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleFSync(path, something, fi);
}

int FuseCallback_Static_VC_SetXAttr(const char *path, const char *name, const char *buffer, size_t size, int something)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_SetXAttr: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleSetXAttr(path, name, buffer, size, something);
}

int FuseCallback_Static_VC_GetXAttr(const char *path, const char *name, char *buffer, size_t size)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_GetXAttr: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleGetXAttr(path, name, buffer, size);
}

int FuseCallback_Static_VC_ListXAttr(const char *path, char *names, size_t size)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_ListXAttr: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleListXAttr(path, names, size);
}

int FuseCallback_Static_VC_RemoveXAttr(const char *path, const char *name)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_RemoveXAttr: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleRemoveXAttr(path, name);
}

int FuseCallback_Static_VC_OpenDir(const char *path, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_OpenDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleOpenDir(path, fi);
}

int FuseCallback_Static_VC_ReadDir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, fuse_readdir_flags flags)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_ReadDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleReadDir(path, buf, filler, offset, fi, flags);
}

int FuseCallback_Static_VC_ReleaseDir(const char *path, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_ReleaseDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleReleaseDir(path, fi);
}

int FuseCallback_Static_VC_FSyncDir(const char *path, int something, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_FSyncDir: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleFSyncDir(path, something, fi);
}

void *FuseCallback_Static_VC_Init(struct fuse_conn_info *conn, struct fuse_config *cfg)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Init: no context (%p)", context);

		return nullptr;
	}

	return ((VolumeContext *) context->private_data)->HandleInit(conn, cfg);
}

void FuseCallback_Static_VC_Destroy(void *private_data)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Destroy: no context (%p)", context);

		return;
	}

	((VolumeContext *) context->private_data)->HandleDestroy(private_data);
}

int FuseCallback_Static_VC_Access(const char *path, int something)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Access: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleAccess(path, something);
}

int FuseCallback_Static_VC_Create(const char *path, mode_t mode, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Create: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleCreate(path, mode, fi);
}

int FuseCallback_Static_VC_Lock(const char *path, struct fuse_file_info *fi, int cmd, struct flock *lck)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Lock: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleLock(path, fi, cmd, lck);
}

int FuseCallback_Static_VC_UTimeNs(const char *path, const struct timespec tv[2], struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_UTimeNs: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleUTimeNs(path, tv, fi);
}

int FuseCallback_Static_VC_BMap(const char *path, size_t blocksize, uint64_t *idx)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_BMap: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleBMap(path, blocksize, idx);
}

int FuseCallback_Static_VC_IoCtl(const char *path, unsigned int cmd, void *arg, struct fuse_file_info *fi, unsigned int flags, void *data)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_IoCtl: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleIoCtl(path, (int) cmd, arg, fi, flags, data);
}

int FuseCallback_Static_VC_Poll(const char *path, struct fuse_file_info *fi, struct fuse_pollhandle *ph, unsigned *reventsp)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_Poll: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandlePoll(path, fi, ph, reventsp);
}

int FuseCallback_Static_VC_WriteBuf(const char *path, struct fuse_bufvec *buf, off_t off, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_WriteBuf: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleWriteBuf(path, buf, off, fi);
}

int FuseCallback_Static_VC_ReadBuf(const char *path, struct fuse_bufvec **bufp, size_t size, off_t off, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_ReadBuf: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleReadBuf(path, bufp, size, off, fi);
}

int FuseCallback_Static_VC_FLock(const char *path, struct fuse_file_info *fi, int op)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_FLock: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleFLock(path, fi, op);
}

int FuseCallback_Static_VC_FAllocate(const char *path, int off0, off_t off1, off_t off2, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_FAllocate: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleFAllocate(path, off0, off1, off2, fi);
}

ssize_t FuseCallback_Static_VC_CopyFileRange(const char *path_in, struct fuse_file_info *fi_in, off_t offset_in, const char *path_out, struct fuse_file_info *fi_out, off_t offset_out, size_t size, int flags)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_CopyFileRange: %s: no context (%p)", path_in, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleCopyFileRange(path_in, fi_in, offset_in, path_out, fi_out, offset_out, size, flags);
}

off_t FuseCallback_Static_VC_LSeek(const char *path, off_t off, int whence, struct fuse_file_info *fi)
{
	struct fuse_context *context = fuse_get_context();

	if ((context == nullptr) || (context->private_data == nullptr))
	{
		LogError("FuseCallback_Static_VC_LSeek: %s: no context (%p)", path, context);

		return -1 * ENODEV;
	}

	return ((VolumeContext *) context->private_data)->HandleSeek(path, off, whence, fi);
}

void FuseCallback_Static_VC_Log(enum fuse_log_level level, const char *fmt, va_list ap)
{
// 	TraceMessage(fmt, ap);
}

void FuseCallback_LowLevel_Init(void *userdata, struct fuse_conn_info *conn)
{
	((LowLevelVolumeContext *) userdata)->HandleLowLevelInit(userdata, conn);
}

void FuseCallback_LowLevel_Destroy(void *userdata)
{
	((LowLevelVolumeContext *) userdata)->HandleLowLevelDestroy(userdata);
}

void FuseCallback_LowLevel_Lookup(fuse_req_t req, fuse_ino_t parent, const char *name)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelLookup(req , parent, name);
}

void FuseCallback_LowLevel_Forget(fuse_req_t req, fuse_ino_t ino, uint64_t nlookup)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelForget(req, ino, nlookup);
}

void FuseCallback_LowLevel_GetAttributes(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelGetAttributes(req, ino, fi);
}

void FuseCallback_LowLevel_SetAttributes(fuse_req_t req, fuse_ino_t ino, struct stat *attr, int to_set, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelSetAttributes(req, ino, attr, to_set, fi);
}

void FuseCallback_LowLevel_ReadLink(fuse_req_t req, fuse_ino_t ino)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelReadLink(req, ino);
}

void FuseCallback_LowLevel_MkNod(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode, dev_t rdev)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelMakeNode(req, parent, name, mode, rdev);
}

void FuseCallback_LowLevel_MkDir(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelMakeDir(req, parent, name, mode);
}

void FuseCallback_LowLevel_Unlink(fuse_req_t req, fuse_ino_t parent, const char *name)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelUnlink(req, parent, name);
}

void FuseCallback_LowLevel_RmDir(fuse_req_t req, fuse_ino_t parent, const char *name)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRmDir(req, parent, name);
}

void FuseCallback_LowLevel_SymLink(fuse_req_t req, const char *link, fuse_ino_t parent, const char *name)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelSymLink(req, link, parent, name);
}

void FuseCallback_LowLevel_Rename(fuse_req_t req, fuse_ino_t parent, const char *name, fuse_ino_t newparent, const char *newname, unsigned int flags)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRename(req, parent, name, newparent, newname, flags);
}

void FuseCallback_LowLevel_Link(fuse_req_t req, fuse_ino_t ino, fuse_ino_t newparent, const char *newname)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelLink(req, ino, newparent, newname);
}

void FuseCallback_LowLevel_Open(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelOpen(req, ino, fi);
}

void FuseCallback_LowLevel_Read(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRead(req, ino, size, off, fi);
}

void FuseCallback_LowLevel_Write(fuse_req_t req, fuse_ino_t ino, const char *buf, size_t size, off_t off, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelWrite(req, ino, buf, size, off, fi);
}

void FuseCallback_LowLevel_Flush(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelFlush(req, ino, fi);
}

void FuseCallback_LowLevel_Release(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRelease(req, ino, fi);
}

void FuseCallback_LowLevel_FSync(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelFSync(req, ino, datasync, fi);
}

void FuseCallback_LowLevel_OpenDir(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelOpenDir(req, ino, fi);
}

void FuseCallback_LowLevel_ReadDir(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelReadDir(req, ino, size, off, fi);
}

void FuseCallback_LowLevel_ReleaseDir(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelReleaseDir(req, ino, fi);
}

void FuseCallback_LowLevel_FSyncDir(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelFSyncDir(req, ino, datasync, fi);
}

void FuseCallback_LowLevel_StatFS(fuse_req_t req, fuse_ino_t ino)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelStatFS(req, ino);
}

void FuseCallback_LowLevel_SetXAttr(fuse_req_t req, fuse_ino_t ino, const char *name, const char *value, size_t size, int flags)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelSetXAttr(req, ino, name, value, size, flags);
}

void FuseCallback_LowLevel_GetXAttr(fuse_req_t req, fuse_ino_t ino, const char *name, size_t size)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelGetXAttr(req, ino, name, size);
}

void FuseCallback_LowLevel_ListXAttr(fuse_req_t req, fuse_ino_t ino, size_t size)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelListXAttr(req, ino, size);
}

void FuseCallback_LowLevel_RemoveXAttr(fuse_req_t req, fuse_ino_t ino, const char *name)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRemoveXAttr(req, ino, name);
}

void FuseCallback_LowLevel_Access(fuse_req_t req, fuse_ino_t ino, int mask)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelAccess(req, ino, mask);
}

void FuseCallback_LowLevel_Create(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelCreate(req, parent, name, mode, fi);
}

void FuseCallback_LowLevel_GetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelGetLock(req, ino, fi, lock);
}

void FuseCallback_LowLevel_SetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock, int sleep)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelSetLock(req, ino, fi, lock, sleep);
}

void FuseCallback_LowLevel_Bmap(fuse_req_t req, fuse_ino_t ino, size_t blocksize, uint64_t idx)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelBmap(req, ino, blocksize, idx);
}

void FuseCallback_LowLevel_IOCtl(fuse_req_t req, fuse_ino_t ino, unsigned int cmd, void *arg, struct fuse_file_info *fi, unsigned flags, const void *in_buf, size_t in_bufsz, size_t out_bufsz)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelIOCtl(req, ino, cmd, arg, fi, flags, in_buf, in_bufsz, out_bufsz);
}

void FuseCallback_LowLevel_Poll(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct fuse_pollhandle *ph)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelPoll(req, ino, fi, ph);
}

void FuseCallback_LowLevel_WriteBuf(fuse_req_t req, fuse_ino_t ino, struct fuse_bufvec *bufv, off_t off, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelWriteBuf(req, ino, bufv, off, fi);
}

void FuseCallback_LowLevel_RetrieveReply(fuse_req_t req, void *cookie, fuse_ino_t ino, off_t offset, struct fuse_bufvec *bufv)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelRetrieveReply(req, cookie, ino, offset, bufv);
}

void FuseCallback_LowLevel_ForgetMulti(fuse_req_t req, size_t count, struct fuse_forget_data *forgets)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelForgetMulti(req, count, forgets);
}

void FuseCallback_LowLevel_FLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, int op)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelFLock(req, ino, fi, op);
}

void FuseCallback_LowLevel_FAllocate(fuse_req_t req, fuse_ino_t ino, int mode, off_t offset, off_t length, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelFAllocate(req, ino, mode, offset, length, fi);
}

void FuseCallback_LowLevel_ReadDirPlus(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelReadDirPlus(req, ino, size, off, fi);
}

void FuseCallback_LowLevel_CopyFileRange(fuse_req_t req, fuse_ino_t ino_in, off_t off_in, struct fuse_file_info *fi_in, fuse_ino_t ino_out, off_t off_out, struct fuse_file_info *fi_out, size_t len, int flags)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelCopyFileRange(req, ino_in, off_in, fi_in, ino_out, off_out, fi_out, len, flags);
}

void FuseCallback_LowLevel_LSeek(fuse_req_t req, fuse_ino_t ino, off_t off, int whence, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelLSeek(req, ino, off, whence, fi);
}

void FuseCallback_LowLevel_TmpFile(fuse_req_t req, fuse_ino_t parent, mode_t mode, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelTmpFile(req, parent, mode, fi);
}

void FuseCallback_LowLevel_StatX(fuse_req_t req, fuse_ino_t ino, int flags, int mask, struct fuse_file_info *fi)
{
	((LowLevelVolumeContext *) fuse_req_userdata(req))->HandleLowLevelStatX(req, ino, flags, mask, fi);
}

struct fuse_operations s_FuseCallbacks_VolumeContext = {
	.getattr = FuseCallback_Static_VC_GetAttr,
	.readlink = FuseCallback_Static_VC_ReadLink,	// int(* 	readlink )(const char *, char *, size_t)
	.mknod = FuseCallback_Static_VC_MkNod, // int(* 	mknod )(const char *, mode_t, dev_t) 
	.mkdir = FuseCallback_Static_VC_MkDir,
	.unlink = FuseCallback_Static_VC_Unlink,
	.rmdir = FuseCallback_Static_VC_RmDir,
	.symlink = FuseCallback_Static_VC_SymLink, // int(* 	symlink )(const char *, const char *)
	.rename = FuseCallback_Static_VC_Rename,
	.link = FuseCallback_Static_VC_Link, // int(* 	link )(const char *, const char *)
	.chmod = FuseCallback_Static_VC_Chmod,
	.chown = FuseCallback_Static_VC_Chown, // int(* 	chown )(const char *, uid_t, gid_t, struct fuse_file_info *fi)
	.truncate = FuseCallback_Static_VC_Truncate,
	.open	= FuseCallback_Static_VC_Open,
	.read	= FuseCallback_Static_VC_Read,
	.write = FuseCallback_Static_VC_Write,
	.statfs = FuseCallback_Static_VC_StatFS, // int(* 	statfs )(const char *, struct statvfs *)
	.flush = FuseCallback_Static_VC_Flush, // int(* 	flush )(const char *, struct fuse_file_info *)
	.release = FuseCallback_Static_VC_Release,
	.fsync = FuseCallback_Static_VC_FSync, // int(* 	fsync )(const char *, int, struct fuse_file_info *)
	.setxattr = FuseCallback_Static_VC_SetXAttr, // int(* 	setxattr )(const char *, const char *, const char *, size_t, int)
	.getxattr = FuseCallback_Static_VC_GetXAttr, // int(* 	getxattr )(const char *, const char *, char *, size_t)
	.listxattr = FuseCallback_Static_VC_ListXAttr, // int(* 	listxattr )(const char *, char *, size_t)
	.removexattr = FuseCallback_Static_VC_RemoveXAttr, // int(* 	removexattr )(const char *, const char *)
	.opendir = FuseCallback_Static_VC_OpenDir,
	.readdir	= FuseCallback_Static_VC_ReadDir,
	.releasedir = FuseCallback_Static_VC_ReleaseDir, // int(* 	releasedir )(const char *, struct fuse_file_info *)
	.fsyncdir = FuseCallback_Static_VC_FSyncDir, // int(* 	fsyncdir )(const char *, int, struct fuse_file_info *)
	.init = FuseCallback_Static_VC_Init, // void *(* 	init )(struct fuse_conn_info *conn, struct fuse_config *cfg)
	.destroy = FuseCallback_Static_VC_Destroy, // void(* 	destroy )(void *private_data)
	.access = FuseCallback_Static_VC_Access, // int(* 	access )(const char *, int)
	.create	= FuseCallback_Static_VC_Create,
	// Note: not supported at the moment, leave it up to kernel
	// .lock = FuseCallback_Static_VC_Lock, // int(* 	lock )(const char *, struct fuse_file_info *, int cmd, struct flock *)
	.utimens = FuseCallback_Static_VC_UTimeNs,
	.bmap = FuseCallback_Static_VC_BMap, // int(* 	bmap )(const char *, size_t blocksize, uint64_t *idx)
	.ioctl = FuseCallback_Static_VC_IoCtl, // int(* 	ioctl )(const char *, unsigned int cmd, void *arg, struct fuse_file_info *, unsigned int flags, void *data)
	.poll = FuseCallback_Static_VC_Poll, // int(* 	poll )(const char *, struct fuse_file_info *, struct fuse_pollhandle *ph, unsigned *reventsp)

	// TODO: Disabling as not working atm, even though I used dummy? ref code from GitHub FUSE depot.
	//.write_buf = FuseCallback_Static_VC_WriteBuf, // int(* 	write_buf )(const char *, struct fuse_bufvec *buf, off_t off, struct fuse_file_info *)
	//.read_buf = FuseCallback_Static_VC_ReadBuf, // int(* 	read_buf )(const char *, struct fuse_bufvec **bufp, size_t size, off_t off, struct fuse_file_info *)

	// Note: not supported at the moment, leave it up to kernel
	// .flock = FuseCallback_Static_VC_FLock, // int(* 	flock )(const char *, struct fuse_file_info *, int op)
	.fallocate = FuseCallback_Static_VC_FAllocate, // int(* 	fallocate )(const char *, int, off_t, off_t, struct fuse_file_info *)
	.copy_file_range = FuseCallback_Static_VC_CopyFileRange, // ssize_t(* 	copy_file_range )(const char *path_in, struct fuse_file_info *fi_in, off_t offset_in, const char *path_out, struct fuse_file_info *fi_out, off_t offset_out, size_t size, int flags)
	.lseek = FuseCallback_Static_VC_LSeek, // off_t(* 	lseek )(const char *, off_t off, int whence, struct fuse_file_info *)
}; 

struct fuse_lowlevel_ops s_FuseLowLevelCallbacks = {
	.init = FuseCallback_LowLevel_Init,
	// .destroy = FuseCallback_LowLevel_Destroy,				// Skipping for the time being, not used in high-level
	.lookup = FuseCallback_LowLevel_Lookup,
	.forget = FuseCallback_LowLevel_Forget,
	.getattr = FuseCallback_LowLevel_GetAttributes,
	.setattr = FuseCallback_LowLevel_SetAttributes,
	// .readlink = FuseCallback_LowLevel_ReadLink,				// Skipping for the time being, not used in high-level
	// .mknod = FuseCallback_LowLevel_MkNod,					// Skipping for the time being, not used in high-level
	.mkdir = FuseCallback_LowLevel_MkDir,
	.unlink = FuseCallback_LowLevel_Unlink,
	.rmdir = FuseCallback_LowLevel_RmDir, 
	//.symlink = FuseCallback_LowLevel_SymLink,					// Skipping for the time being, not used in high-level
	.rename = FuseCallback_LowLevel_Rename,
	//.link = FuseCallback_LowLevel_Link,						// Skipping for the time being, not used in high-level
	.open = FuseCallback_LowLevel_Open,
	.read = FuseCallback_LowLevel_Read,
	.write = FuseCallback_LowLevel_Write,
	.flush = FuseCallback_LowLevel_Flush,
	.release = FuseCallback_LowLevel_Release,
	//.fsync = FuseCallback_LowLevel_FSync,						// Skipping for the time being, no-op in high-level
	.opendir = FuseCallback_LowLevel_OpenDir,
	.readdir  = FuseCallback_LowLevel_ReadDir,
	.releasedir = FuseCallback_LowLevel_ReleaseDir,
	//.fsyncdir = FuseCallback_LowLevel_FSyncDir,				// Skipping for the time being, not used in high-level
	.statfs = FuseCallback_LowLevel_StatFS,
	.setxattr = FuseCallback_LowLevel_SetXAttr,
	.getxattr = FuseCallback_LowLevel_GetXAttr,
	.listxattr  = FuseCallback_LowLevel_ListXAttr,
	.removexattr = FuseCallback_LowLevel_RemoveXAttr,
	.access = FuseCallback_LowLevel_Access,					// Skipping for the time being, high-level returns always-true. Might be interesting _for later_
	.create = FuseCallback_LowLevel_Create,
	//.getlk = FuseCallback_LowLevel_GetLock,					// Skipping for the time being, not used in high-level?
	//.setlk = FuseCallback_LowLevel_SetLock,					// Skipping for the time being, not used in high-level?
	//.bmap = FuseCallback_LowLevel_Bmap,						// Skipping for the time being, not used in high-level
	//.ioctl = FuseCallback_LowLevel_IOCtl,						// Skipping for the time being, not used in high-level
	//.poll = FuseCallback_LowLevel_Poll,						// Skipping for the time being, not used in high-level
	//.write_buf = FuseCallback_LowLevel_WriteBuf,				// Skipping for the time being, not relevant?
	//.retrieve_reply = FuseCallback_LowLevel_RetrieveReply,	// Skipping for the time being, not relevant?
	.forget_multi = FuseCallback_LowLevel_ForgetMulti,
	//.flock = FuseCallback_LowLevel_FLock,						// Skipping for the time being, not used in high-level?
	//.fallocate = FuseCallback_LowLevel_FAllocate,				// Skipping for the time being, not used in high-level
	.readdirplus = FuseCallback_LowLevel_ReadDirPlus,
	.copy_file_range = FuseCallback_LowLevel_CopyFileRange,
	//.lseek = FuseCallback_LowLevel_LSeek,						// Skipping for the time being, not used in high-level
#if defined(OS_OSX)
	//.tmpfile = FuseCallback_LowLevel_TmpFile,
	//.statx = FuseCallback_LowLevel_StatX,
#endif
};
