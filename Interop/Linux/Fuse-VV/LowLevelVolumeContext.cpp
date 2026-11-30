#include "Core.h"
#include "LowLevelVolumeContext.h"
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

extern struct fuse_lowlevel_ops s_FuseLowLevelCallbacks;
const double DefaultDataValidityInSeconds = 120.0;

LowLevelVolumeContext *CreateLowLevelContext()
{
	return new LowLevelVolumeContext();
}

LowLevelVolumeContext *GetLowLevelContext(THANDLE_TYPE &handle)
{
	return (LowLevelVolumeContext *) handle;
}

void DestroyLowLevelContext(THANDLE_TYPE &handle)
{
	delete (LowLevelVolumeContext *) handle;
}

bool LowLevelFillDirectoryEntry(fuse_req_t request, char *buffer, size_t bufferSize, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset, size_t& entrySize)
{
	struct stat stbuf = { 0 };
	LowLevelVolumeContext *ctx = ((LowLevelVolumeContext *) fuse_req_userdata(request));

	ApiStatToSysStat(*info, stbuf, ctx->m_MountingUserUid, ctx->m_MountingUserGid);

	entrySize = fuse_add_direntry(request, buffer, bufferSize, name, &stbuf, offset);

	return (entrySize <= bufferSize);
}

bool LowLevelFillDirectoryEntryPlus(fuse_req_t request, char *buffer, size_t bufferSize, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset, size_t& entrySize)
{
	::Log(LogLevel::Verbose, "LowLevelFillDirectoryEntryPlus: starting");
	::Log(LogLevel::Verbose, "LowLevelFillDirectoryEntryPlus: params");
	::Log(LogLevel::Verbose, "LowLevelFillDirectoryEntryPlus: params: buffer %p, size %d, entry name '%s', info %p, offset %d, entry size %d", buffer, bufferSize, name, info, offset, entrySize);

	fuse_entry_param e = { 0 };
	LowLevelVolumeContext *ctx = ((LowLevelVolumeContext *) fuse_req_userdata(request));

	ApiStatToSysStat(*info, e.attr, ctx->m_MountingUserUid, ctx->m_MountingUserGid);
	e.ino = e.attr.st_ino;

	// TODO: Disabling as potential suspect of volume misbehaving
	e.attr_timeout = DefaultDataValidityInSeconds;
	e.entry_timeout = DefaultDataValidityInSeconds;

	::Log(LogLevel::Verbose, "LowLevelFillDirectoryEntryPlus: invoking filler ~ `fuse_add_direntry_plus`");

	entrySize = fuse_add_direntry_plus(request, buffer, bufferSize, name, &e, offset);

	::Log(LogLevel::Verbose, "LowLevelFillDirectoryEntryPlus: filler complete, entry size %d vs. buffer size %d", entrySize, bufferSize);
	
	return (entrySize <= bufferSize);
}

ApiResult LowLevelVolumeContext::Initialize(FuseFlags flags, T_ModuleApi_LoggerCallback loggerCallback, unsigned int uid, unsigned int gid, LogLevel minimumLoggingLevel)
{
	m_FuseFlags = flags;
	m_Logger = loggerCallback;
	m_MinimumLoggingLevel = minimumLoggingLevel;
	m_MountingUserUid = uid;
	m_MountingUserGid = gid;

	Log(LogLevel::Info, "Low-level volume initialization: minimum log level is %d, flags are %x", minimumLoggingLevel, flags);
	Log(LogLevel::Info, "\tMounting user ID %d (group ID %d)", m_MountingUserUid, m_MountingUserGid);

	return ApiResult::Success;
}

void LowLevelVolumeContext::Log(LogLevel level, const char * format, ...)
{
	if (level < m_MinimumLoggingLevel)
	{
		return;
	}

	va_list args;

	va_start(args, format);
	
	if (m_Logger != nullptr)
	{
		::LogImpl(m_Logger, m_MinimumLoggingLevel, level, format, args);
	}
	else
	{
		::LogV(level, format, args);
	}

	va_end(args);
}

ApiResult LowLevelVolumeContext::BindApi(char const * const mountPath, T_Fuse_LowLevelApi *callbacks)
{
	Log(LogLevel::Verbose, "VolumeContext::BindApi: starting...");

	const char* version = fuse_pkgversion();

	Log(LogLevel::Info, "Initializing volume on FUSE '%s'", version);

	m_Callbacks = *callbacks;

	char dummy[128] = { "dummy" };
	char * argv[1] = { dummy };

	struct fuse_args args = FUSE_ARGS_INIT(1, argv);

	fuse_opt_parse(&args, NULL, NULL, NULL);

	if (((uint) m_FuseFlags & (uint) FuseFlags::FuseLibDebug) == (uint) FuseFlags::FuseLibDebug)
	{
		Log(LogLevel::Info, "Setting `debug`");

		fuse_opt_add_arg(&args, "-d"); 
	}

#if defined(OS_OSX)
	if (((uint) m_FuseFlags & (uint) FuseFlags::PerThreadDeviceDescriptor) == (uint) FuseFlags::PerThreadDeviceDescriptor)
	{
		Log(LogLevel::Info, "Setting `clone_fd`");

		fuse_opt_add_arg(&args, "-o"); 
		fuse_opt_add_arg(&args, "clone_fd"); 
	}

	if (((uint) m_FuseFlags & (uint) FuseFlags::AutoXAttr) == (uint) FuseFlags::AutoXAttr)
	{
		Log(LogLevel::Info, "Setting `autoxattr`");

		fuse_opt_add_arg(&args, "-o"); 
		fuse_opt_add_arg(&args, "auto_xattr"); 
	}
#endif

	fuse_opt_add_arg(&args, "-o"); 
	fuse_opt_add_arg(&args, "allow_other"); 
	
	if (((uint) m_FuseFlags & (uint) FuseFlags::DefaultPermissions) == (uint) FuseFlags::DefaultPermissions)
	{
		Log(LogLevel::Info, "Setting `default_permissions`");

		fuse_opt_add_arg(&args, "-o"); 
		fuse_opt_add_arg(&args, "default_permissions"); 
	}

#if defined(OS_OSX)
	fuse_opt_add_arg(&args, "-o"); 
	fuse_opt_add_arg(&args, "negative_vncache"); 
	
	// TODO Figure out where to get this to match kernel limit
	Log(LogLevel::Info, "Setting `iosize`");

	fuse_opt_add_arg(&args, "-o"); 
	fuse_opt_add_arg(&args, "iosize=33554432"); 
#endif

	struct fuse_session *se = NULL;

	int ret = -1;
	int mountResult = 0;

	m_Fuse = fuse_session_new(&args, &s_FuseLowLevelCallbacks, sizeof(s_FuseLowLevelCallbacks), this);

	if (m_Fuse == nullptr)
	{
	 	LogError("VolumeContext::BindApi: fuse_session_new failed");

		ret = 3;
		goto err_out1;
	}

	if (fuse_set_signal_handlers(se) != 0) {
		LogError("BindApi: fuse_set_signal_handlers failed");
		
		ret = 6;
		goto err_out2;
	}
	
	Log(LogLevel::Verbose, "VolumeContext::BindApi: mounting to '%s'...", mountPath);

	mountResult = fuse_session_mount(m_Fuse, mountPath);

	if (mountResult != 0) {

	 	LogError("BindApi: fuse_mount to '%s' failed: %d (0x%x)", mountPath, mountResult, mountResult);

		ret = 4;
		goto err_out3;
	}

	if (fuse_daemonize(true) != 0)
	{
	 	LogError("BindApi: fuse_daemonize failed");

		ret = 5;
		goto err_out3;
	}

	Log(LogLevel::Verbose, "BindApi: fuse_main done");

	return ApiResult::Success;

err_out3:
	fuse_remove_signal_handlers(m_Fuse);

err_out2:
	fuse_session_destroy(m_Fuse);

err_out1:
	fuse_opt_free_args(&args);


	LogError("BindApi: fuse_main done, failed?: %x", ret);

	return ((ret > 0) ? ApiResult::Error : ApiResult::Success);
}

ApiResult LowLevelVolumeContext::PumpEvents(unsigned int maxIdleThreads, unsigned int maxThreads, int cloneFd)
{
	Log(LogLevel::Info, "Native: PumpEvents");

	// if (opts.singlethread)
	// int ret = fuse_loop(m_Fuse);

	struct fuse_loop_config *config = fuse_loop_cfg_create();

	fuse_loop_cfg_set_idle_threads(config, maxIdleThreads);
	fuse_loop_cfg_set_max_threads(config, maxThreads);

	Log(LogLevel::Info, "Setting `max idle threads` to %d", maxIdleThreads);
	Log(LogLevel::Info, "Setting `max threads` to %d", maxThreads);

	if (cloneFd != 0)
	{
		Log(LogLevel::Info, "Setting `clonefd`");
		fuse_loop_cfg_set_clone_fd(config, 1);
	}

	int ret = fuse_session_loop_mt(m_Fuse, config);

	fuse_loop_cfg_destroy(config);

	Log(LogLevel::Info, "Native: PumpEvents done (%x)", ret);

	return ApiResult::Success;
}

ApiResult LowLevelVolumeContext::TerminateEventPump()
{
	Log(LogLevel::Verbose, "TerminateEventPump");

	struct fuse_session *se = NULL;

	// se = fuse_get_session(m_Fuse);

	fuse_session_exit(m_Fuse);

	// Issue dummy IO operation to force the pump to end
	// TODO: Is this going to work with MT version of the pump?
	// FILE *fptr = fopen("/tmp/fuse/a", "r");

	// fclose(fptr);

	Log(LogLevel::Verbose, "TerminateEventPump done");

	return ApiResult::Success;
}

ApiResult LowLevelVolumeContext::Unmount()
{
	Log(LogLevel::Verbose, "Unmount");

	fuse_session_unmount(m_Fuse);
	fuse_remove_signal_handlers(m_Fuse);
	fuse_session_destroy(m_Fuse);

	Log(LogLevel::Verbose, "Unmount done");
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::Finalize()
{
}

void LowLevelVolumeContext::LogIfNonZero(const char *category, int count)
{
	if (count > 0)
	{
		Log(LogLevel::Info, "%s: %d", category, count);
	}
}

void LowLevelVolumeContext::ReportStats()
{
	// TODO: Log stats
	OpStats current = m_Stats;

	// LogIfNonZero("Write", current.m_Count_Write - m_LastStats.m_Count_Write);
	// LogIfNonZero("Access", current.m_Count_Access - m_LastStats.m_Count_Access);
	// LogIfNonZero("Lookup", current.m_Count_Lookup - m_LastStats.m_Count_Lookup);
	// LogIfNonZero("Forget", current.m_Count_Forget - m_LastStats.m_Count_Forget);

	m_LastStats = current;
}

void *LowLevelVolumeContext::HandleLowLevelInit(void *userdata, struct fuse_conn_info *conn)
{
	UNUSED_VARIABLE(userdata);
	
	Log(LogLevel::Verbose, "HandleInit: FUSE '%d' (%s)", fuse_version(), fuse_pkgversion());
	
#if defined(OS_OSX) 
	Log(LogLevel::Error, "HandleInit (no-op): Max write '%d' Max read '%d' Max background: '%d' Congrestion threshold: '%d' Request timeout: '%d' seconds", conn->max_write, conn->max_read, conn->max_background, conn->congestion_threshold, conn->request_timeout);
#else
	Log(LogLevel::Error, "HandleInit (no-op): Max write '%d' Max read '%d' Max background: '%d' Congrestion threshold: '%d'", conn->max_write, conn->max_read, conn->max_background, conn->congestion_threshold);
#endif

#if defined(OS_OSX) 
	Log(LogLevel::Info, "HandleInit: capable: '%x, %x'", conn->capable_ext, conn->capable_darwin);
#else
	Log(LogLevel::Info, "HandleInit: capable: '%x'", conn->capable);
#endif

#if defined(OS_OSX) 
	if (((uint) m_FuseFlags & (uint) FuseFlags::ParallelDirOps) == (uint) FuseFlags::ParallelDirOps)
	{
		Log(LogLevel::Info, "Setting `parallel dirops`");

		fuse_set_feature_flag(conn, FUSE_CAP_PARALLEL_DIROPS);
	}

	if (((uint) m_FuseFlags & (uint) FuseFlags::WriteBack) == (uint) FuseFlags::WriteBack)
	{
		Log(LogLevel::Info, "Setting `writeback cache`");

		fuse_set_feature_flag(conn, FUSE_CAP_WRITEBACK_CACHE);
	}

	if (((uint) m_FuseFlags & (uint) FuseFlags::DarwinThreadSafe) == (uint) FuseFlags::DarwinThreadSafe)
	{
		Log(LogLevel::Info, "Setting `darwin thread-safe`");

		fuse_darwin_set_feature_flag(conn, FUSE_DARWIN_CAP_THREAD_SAFE);
	}
#else
	if (((uint) m_FuseFlags & (uint) FuseFlags::ParallelDirOps) == (uint) FuseFlags::ParallelDirOps)
	{
		conn->want |= FUSE_CAP_PARALLEL_DIROPS;
	}

	if (((uint) m_FuseFlags & (uint) FuseFlags::WriteBack) == (uint) FuseFlags::WriteBack)
	{
		conn->want |= FUSE_CAP_WRITEBACK_CACHE;
	}
#endif

#if defined(OS_OSX) 
	Log(LogLevel::Info, "HandleInit: want: '%x, %x'", conn->want_ext, conn->want_darwin);
#else
	Log(LogLevel::Info, "HandleInit: want: '%x'", conn->want);
#endif

	/* Disable the receiving and processing of FUSE_INTERRUPT requests */
#if defined(OS_OSX)
	// TODO Figure out where to get this to match kernel limit
	conn->max_write = 33554432;

	// TODO This does nothing
	conn->request_timeout = 3;

	// Not handling interrupt requests at all ("at the moment")
	conn->no_interrupt = 1;
#endif

	// TODO: This should be high-level only
	// TODO: Really?
	// This is necessary for kernel to honor inode IDs supplied by volume
	// cfg->use_ino = 1;

	return this;
}
 
void LowLevelVolumeContext::HandleLowLevelDestroy(void *userdata) { /* TODO */ }

void LowLevelVolumeContext::HandleLowLevelLookup(fuse_req_t& request, fuse_ino_t parent, const char *name)
{
	T_ApiFsoStatInfo statInfo = { 0 };
	IoResult result = m_Callbacks.Lookup(request, parent, name, &statInfo);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteLookupRequest(request, result, &statInfo);
}

ApiResult LowLevelVolumeContext::CompleteLookupRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *stat)
{
	fuse_entry_param e = { 0 };

	e.attr_timeout = DefaultDataValidityInSeconds;
	e.entry_timeout = DefaultDataValidityInSeconds;

	if (result != IoResult::SUCCESS)
	{
		Log(LogLevel::Verbose, "CompleteLookupRequest: failed, %d (%x)", result, result);

		// fuse_reply_err(request, (int) result);
		// Replying using entry to pass in timeout (negative lookup)
		e.ino = 0;
		fuse_reply_entry(request, &e);	

		return ApiResult::Success;
	}
	
	ApiStatToSysStat(*stat, e.attr, m_MountingUserUid, m_MountingUserGid);
	e.ino = e.attr.st_ino;

	Log(LogLevel::Verbose, "CompleteLookupRequest: found: %d (%x)", e.ino, e.attr.st_ino);

	fuse_reply_entry(request, &e);	

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelGetAttributes(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	T_ApiFsoStatInfo statInfo = { 0 };
	T_ApiFsoInfo fsoInfo = { 0 };
	
	if (fi != nullptr)
	{
		fsoInfo.Valid = true;
		// https://libfuse.github.io/doxygen/structfuse__file__info.html#a45314d0b92a8d4c9de33d996aa59ada8
		// fsoInfo.Flags = fi->flags;
		fsoInfo.ContextTag = fi->fh;
	}

	IoResult result = m_Callbacks.GetAttributes(request, ino, &fsoInfo, &statInfo);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteGetAttributesRequest(request, result, &statInfo);
}

ApiResult LowLevelVolumeContext::CompleteGetAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *fsoInfo)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);

		return ApiResult::Success;
	}
	
	struct stat attr = { 0 };
	
	ApiStatToSysStat(*fsoInfo, attr, m_MountingUserUid, m_MountingUserGid);
	
	fuse_reply_attr(request, &attr, DefaultDataValidityInSeconds);	
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelSetAttributes(fuse_req_t request, fuse_ino_t ino, struct stat *attr, int to_set, struct fuse_file_info *fi)
{
	T_ApiFsoStatInfo statInfo = { 0 };
	T_ApiFsoInfo fsoInfo = { 0 };
	
	if (fi != nullptr)
	{
		fsoInfo.Valid = true;
		// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#a6a95408dd79575df7f6c64e55f1e973b
		// fsoInfo.Flags = fi->flags;
		fsoInfo.ContextTag = fi->fh;
	}

	SysStatToApiStat(*attr, statInfo);

	IoResult result = m_Callbacks.SetAttributes(request, ino, &fsoInfo, &statInfo, to_set);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteSetAttributesRequest(request, result, &statInfo);
}

ApiResult LowLevelVolumeContext::CompleteSetAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *fsoInfo)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);

		return ApiResult::Success;
	}
	
	struct stat attr = { 0 };
	
	ApiStatToSysStat(*fsoInfo, attr, m_MountingUserUid, m_MountingUserGid);
	
	fuse_reply_attr(request, &attr, DefaultDataValidityInSeconds);	
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelMakeDir(fuse_req_t request, fuse_ino_t parent, const char *name, mode_t mode)
{
	T_ApiFsoStatInfo statInfo = { 0 };
	IoResult result = m_Callbacks.MkDir(request, parent, name, (T_ApiFileAccessMode) mode, &statInfo);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteMkDirRequest(request, result, &statInfo);
}

ApiResult LowLevelVolumeContext::CompleteMkDirRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *stat)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);

		return ApiResult::Success;
	}
	
	fuse_entry_param e = { 0 };

	ApiStatToSysStat(*stat, e.attr, m_MountingUserUid, m_MountingUserGid);

	e.ino = e.attr.st_ino;

	// TODO: The timeout should be large (https://libfuse.github.io/doxygen/structfuse__entry__param.html) 
	e.attr_timeout = DefaultDataValidityInSeconds;
	e.entry_timeout = DefaultDataValidityInSeconds;

	fuse_reply_entry(request, &e);	

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelUnlink(fuse_req_t request, fuse_ino_t parent, const char *name)
{
	IoResult result = m_Callbacks.Unlink(request, parent, name);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteGenericRequest(request, result);
}

ApiResult LowLevelVolumeContext::CompleteGenericRequest(fuse_req_t request, IoResult result)
{
	fuse_reply_err(request, (int) result);

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelRmDir(fuse_req_t request, fuse_ino_t parent, const char *name)
{
	IoResult result = m_Callbacks.Unlink(request, parent, name);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteGenericRequest(request, result);	
}

void LowLevelVolumeContext::HandleLowLevelRename(fuse_req_t request, fuse_ino_t parent, const char *name, fuse_ino_t newparent, const char *newname, unsigned int flags)
{
	IoResult result = m_Callbacks.Rename(request, parent, name, newparent, newname, flags);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteGenericRequest(request, result);	
}

void LowLevelVolumeContext::HandleLowLevelOpen(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	T_ApiFsoOpenResponse response = { 0 };
	IoResult result = m_Callbacks.Open(request, ino, fi != nullptr ? fi->flags : 0, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteOpenRequest(request, result, &response);
}

void ApiOpenResponseToFi(T_ApiFsoOpenResponse& response, fuse_file_info &fi)
{
	fi.fh = response.Handle;
	fi.direct_io = response.DirectIO;
	fi.keep_cache = response.KeepCache;
	fi.cache_readdir = response.CacheReadDir;
	fi.nonseekable = response.NonSeekable;
	fi.noflush = response.NoFlush;
	fi.parallel_direct_writes = response.ParallelDirectWrites;
}

ApiResult LowLevelVolumeContext::CompleteOpenRequest(fuse_req_t request, IoResult result, T_ApiFsoOpenResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	// https://libfuse.github.io/doxygen/fuse-3_817_83_2lib_2fuse__lowlevel_8c_source.html#l00406
	fuse_file_info fi = { 0 };
	
	ApiOpenResponseToFi(*response, fi);
	fuse_reply_open(request, &fi);	
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelRead(fuse_req_t request, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	T_ApiFsoReadResponse response = { 0 };
	T_ApiFsoInfo fsoInfo = { 0 };
	
	if (fi != nullptr)
	{
		fsoInfo.Valid = true;
		// https://libfuse.github.io/doxygen/structfuse__file__info.html#a45314d0b92a8d4c9de33d996aa59ada8
		// fsoInfo.Flags = fi->flags;
		fsoInfo.ContextTag = fi->fh;
	}
	
	IoResult result = m_Callbacks.Read(request, ino, &fsoInfo, off, size, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteReadRequest(request, result, &response);
}

ApiResult LowLevelVolumeContext::CompleteReadRequest(fuse_req_t request, IoResult result, T_ApiFsoReadResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	fuse_reply_buf(request, response->Buffer, response->ActualContentLength);
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelSetXAttr(fuse_req_t request, fuse_ino_t ino, const char *name, const char *value, size_t size, int flags)
{
	IoResult result = m_Callbacks.SetExtendedAttribute(request, ino, name, value, size, flags);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteSetExtendedAttributeRequest(request, result);
}

ApiResult LowLevelVolumeContext::CompleteSetExtendedAttributeRequest(fuse_req_t request, IoResult result)
{
	// This is universal reply in this case - just passing the result back to kernel
	fuse_reply_err(request, (int) result);
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelGetXAttr(fuse_req_t request, fuse_ino_t ino, const char *name, size_t size)
{
	T_ApiFsoGetExtendedAttributeResponse response = { 0 };
	IoResult result = m_Callbacks.GetExtendedAttribute(request, ino, name, size, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteGetExtendedAttributeRequest(request, result, &response);
}

ApiResult LowLevelVolumeContext::CompleteGetExtendedAttributeRequest(fuse_req_t request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#aaed65c2801391c35ad0c60e73a0c43d9
	if (response->RequestedSize == 0)
	{
		// If size is zero, the size of the value should be sent with fuse_reply_xattr.
		fuse_reply_xattr(request, response->ActualAttributeSize);
		
		return ApiResult::Success;
	}
	
	if (response->ActualAttributeSize <= response->RequestedSize)
	{
		// If the size is non-zero, and the value fits in the buffer, the value should be sent with fuse_reply_buf.
		fuse_reply_buf(request, response->Buffer, response->ActualAttributeSize);
		
		return ApiResult::Success;
	}
	
	// If the size is too small for the value, the ERANGE error should be sent.
	fuse_reply_err(request, ERANGE);

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelRemoveXAttr(fuse_req_t request, fuse_ino_t ino, const char *name)
{
	IoResult result = m_Callbacks.RemoveExtendedAttribute(request, ino, name);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteRemoveExtendedAttributeRequest(request, result);
}

ApiResult LowLevelVolumeContext::CompleteRemoveExtendedAttributeRequest(fuse_req_t request, IoResult result)
{
	// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#a15be6632986e6be8660071e1d71ffe51
	// This is universal reply in this case - just passing the result back to kernel
	fuse_reply_err(request, (int) result);
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelReadDir(fuse_req_t request, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReadDir: starting...");

	T_ApiFsoReadDirResponse response = { 0 };
	T_ApiFsoInfo fsoInfo = { 0 };
	
	if (fi != nullptr)
	{
		fsoInfo.Valid = true;
		// Flags are not valid for ReadDir - https://libfuse.github.io/doxygen/structfuse__file__info.html#a45314d0b92a8d4c9de33d996aa59ada8
		// fsoInfo.Flags = fi->flags;
		fsoInfo.ContextTag = fi->fh;
	}
	
	// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#af1ef8e59e0cb0b02dc0e406898aeaa51
	IoResult result = m_Callbacks.ReadDir(request, ino, &fsoInfo, off, size, LowLevelFillDirectoryEntry, &response);
	
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReadDir: callback complete: %d", (int) result);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteReadDirRequest(request, result, &response);
}

void LowLevelVolumeContext::HandleLowLevelReadDirPlus(fuse_req_t request, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReadDirPlus: starting...");

	T_ApiFsoReadDirResponse response = { 0 };
	T_ApiFsoInfo fsoInfo = { 0 };
	
	if (fi != nullptr)
	{
		fsoInfo.Valid = true;
		// Flags are not valid for ReadDirPlus - https://libfuse.github.io/doxygen/structfuse__file__info.html#a45314d0b92a8d4c9de33d996aa59ada8
		// fsoInfo.Flags = fi->flags;
		fsoInfo.ContextTag = fi->fh;
	}
	
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReadDirPlus: calling into managed...");

	IoResult result = m_Callbacks.ReadDirPlus(request, ino, &fsoInfo, off, size, LowLevelFillDirectoryEntryPlus, &response);

	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReadDirPlus: callback complete: %d", (int) result);

	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteReadDirRequest(request, result, &response);
}

ApiResult LowLevelVolumeContext::CompleteReadDirRequest(fuse_req_t request, IoResult result, T_ApiFsoReadDirResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	fuse_reply_buf(request, response->Buffer, response->ActualContentLength);
	
	return ApiResult::Success;	
}

void LowLevelVolumeContext::HandleLowLevelForget(fuse_req_t request, fuse_ino_t ino, uint64_t nlookup)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelForget: starting...");

	IoResult result = m_Callbacks.Forget(ino, nlookup);

	UNUSED_VARIABLE(result);
	fuse_reply_none(request);
}

void LowLevelVolumeContext::HandleLowLevelForgetMulti(fuse_req_t request, size_t count, struct fuse_forget_data *forgets)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelForgetMulti: starting...");
	
	for (int index = 0; index < count; ++index)
	{
		IoResult result = m_Callbacks.Forget(forgets[index].ino, forgets[index].nlookup);
		
		UNUSED_VARIABLE(result);
	}

	fuse_reply_none(request);
}

void LowLevelVolumeContext::HandleLowLevelRelease(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelRelease: starting...");

	if (fi == nullptr)
	{
		return;
	}
	
	T_ApiFsoInfo fsoInfo = { 0 };
	
	fsoInfo.Valid = true;
	fsoInfo.Flags = fi->flags;
	fsoInfo.ContextTag = fi->fh;

	IoResult result = m_Callbacks.Release(request, ino, &fsoInfo);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteReleaseRequest(request, result);
}

ApiResult LowLevelVolumeContext::CompleteReleaseRequest(fuse_req_t request, IoResult result)
{
	fuse_reply_err(request, (int) result);

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelReleaseDir(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	Log(LogLevel::Verbose, "LowLevelVolumeContext::HandleLowLevelReleaseDir: starting...");

	if (fi == nullptr)
	{
		return;
	}
	
	T_ApiFsoInfo fsoInfo = { 0 };
	
	fsoInfo.Valid = true;
	fsoInfo.Flags = fi->flags;
	fsoInfo.ContextTag = fi->fh;

	IoResult result = m_Callbacks.Release(request, ino, &fsoInfo);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteReleaseRequest(request, result);
}

void LowLevelVolumeContext::HandleLowLevelOpenDir(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	T_ApiFsoOpenResponse response = { 0 };
	IoResult result = m_Callbacks.Open(request, ino, fi != nullptr ? fi->flags : 0, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteOpenRequest(request, result, &response);
}

void LowLevelVolumeContext::HandleLowLevelWrite(fuse_req_t request, fuse_ino_t ino, const char *buf, size_t size, off_t off, struct fuse_file_info *fi)
{
	if (fi == nullptr)
	{
		return;
	}
	
	T_ApiFsoInfo fsoInfo = { 0 };
	
	fsoInfo.Valid = true;
	fsoInfo.Flags = fi->flags;
	fsoInfo.ContextTag = fi->fh;
	
	size_t bytesWritten = 0;	
	IoResult result = m_Callbacks.Write(request, ino, buf, size, off, &fsoInfo, &bytesWritten);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteWriteRequest(request, result, bytesWritten);	
}

ApiResult LowLevelVolumeContext::CompleteWriteRequest(fuse_req_t request, IoResult result, size_t bytesWritten)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);

		return ApiResult::Success;
	}
	
	fuse_reply_write(request, bytesWritten);	

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelFlush(fuse_req_t request, fuse_ino_t ino, struct fuse_file_info *fi)
{
	if (fi == nullptr)
	{
		return;
	}
	
	T_ApiFsoInfo fsoInfo = { 0 };
	
	fsoInfo.Valid = true;
	fsoInfo.Flags = fi->flags;
	fsoInfo.ContextTag = fi->fh;
	
	IoResult result = m_Callbacks.Flush(request, &fsoInfo);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteGenericRequest(request, result);
}

void LowLevelVolumeContext::HandleLowLevelStatFS(fuse_req_t request, fuse_ino_t ino)
{
	T_StatFsInfo info = { 0 };
	IoResult result = m_Callbacks.StatFS(request, &info);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteStatFSRequest(request, result, &info);
}

ApiResult LowLevelVolumeContext::CompleteStatFSRequest(fuse_req_t request, IoResult result, T_StatFsInfo *info)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);

		return ApiResult::Success;
	}

	struct statvfs nativeStats;

	StatFsInfoToStatVfs(*info, &nativeStats);
	
	fuse_reply_statfs(request, &nativeStats);

	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelListXAttr(fuse_req_t request, fuse_ino_t ino, size_t size)
{
	T_ApiFsoGetExtendedAttributeResponse response = { 0 };
	
	// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#af1ef8e59e0cb0b02dc0e406898aeaa51
	IoResult result = m_Callbacks.ListXAttributes(request, ino, size, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteListXAttributesRequest(request, result, &response);
}

ApiResult LowLevelVolumeContext::CompleteListXAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	// https://libfuse.github.io/doxygen/structfuse__lowlevel__ops.html#a0f084e779f3fbd407bb5d0890bf0ef6b
	if (response->RequestedSize == 0)
	{
		// If size is zero, the size of the value should be sent with fuse_reply_xattr.
		fuse_reply_xattr(request, response->ActualAttributeSize);
		
		return ApiResult::Success;
	}
	
	if (response->ActualAttributeSize <= response->RequestedSize)
	{
		// If the size is non-zero, and the value fits in the buffer, the value should be sent with fuse_reply_buf.
		fuse_reply_buf(request, response->Buffer, response->ActualAttributeSize);
		
		return ApiResult::Success;
	}
	
	// If the size is too small for the value, the ERANGE error should be sent.
	fuse_reply_err(request, ERANGE);

	return ApiResult::Success;	
}

void LowLevelVolumeContext::HandleLowLevelCreate(fuse_req_t request, fuse_ino_t parent, const char *name, mode_t mode, struct fuse_file_info *fi)
{
	T_ApiFsoCreateResponse response = { 0 };
	IoResult result = m_Callbacks.Create(request, parent, name, (T_ApiFileAccessMode) mode, fi != nullptr ? fi->flags : 0, &response);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}
	
	CompleteCreateRequest(request, result, &response);	
}

ApiResult LowLevelVolumeContext::CompleteCreateRequest(fuse_req_t request, IoResult result, T_ApiFsoCreateResponse *response)
{
	if (result != IoResult::SUCCESS)
	{
		Log(LogLevel::Verbose, "CompleteCreateRequest: failed, %d (%x)", result, result);
		
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}
	
	// https://libfuse.github.io/doxygen/fuse-3_817_83_2include_2fuse__lowlevel_8h.html#abea78d22349198f8370d7cb91fbf05ed
	fuse_file_info fi = { 0 };
	
	ApiOpenResponseToFi(response->Open, fi);
	
	fuse_entry_param e = { 0 };
	
	ApiStatToSysStat(response->Info, e.attr, m_MountingUserUid, m_MountingUserGid);
	e.ino = e.attr.st_ino;
	// TODO: Disabling as potential suspect of volume misbehaving
	// e.attr_timeout = DefaultDataValidityInSeconds;
	// e.entry_timeout = DefaultDataValidityInSeconds;

	Log(LogLevel::Verbose, "CompleteCreateRequest: %d (%x)", e.ino, e.attr.st_ino);

	fuse_reply_create(request, &e, &fi);	
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelCopyFileRange(fuse_req_t request, fuse_ino_t ino_in, off_t off_in, struct fuse_file_info *fi_in, fuse_ino_t ino_out, off_t off_out, struct fuse_file_info *fi_out, size_t len, int flags)
{
	if ((fi_in == nullptr) || (fi_out == nullptr))
	{
		fuse_reply_err(request, ENOTSUP);

		return;
	}

	T_ApiFsoInfo sourceFileInfo = { 0 }, targetFileInfo = { 0 };

	sourceFileInfo.Valid = true;
	sourceFileInfo.ContextTag= fi_in->fh;
	targetFileInfo.Valid = true;
	targetFileInfo.ContextTag= fi_out->fh;

	size_t bytesWritten = 0;
	IoResult result = m_Callbacks.CopyFileRange(&sourceFileInfo, off_in, &targetFileInfo, off_out, len, flags, &bytesWritten);
	
	CompleteCopyFileRangeRequest(request, result, bytesWritten);
}

ApiResult LowLevelVolumeContext::CompleteCopyFileRangeRequest(fuse_req_t request, IoResult result, size_t bytesWritten)
{
	Log(LogLevel::Verbose, "HandleCopyFileRange (end): %d (0x%x), %x", result, result, bytesWritten);

	if (result != IoResult::SUCCESS)
	{
		fuse_reply_err(request, (int) result);
		
		return ApiResult::Success;
	}

	fuse_reply_write(request, bytesWritten);
	
	return ApiResult::Success;
}

void LowLevelVolumeContext::HandleLowLevelAccess(fuse_req_t request, fuse_ino_t ino, int mask)
{
	IoResult result = m_Callbacks.Access(request, ino, mask);
	
	if (result == IoResult::COMPLETES_ASYNCHRONOUSLY)
	{
		return;
	}

	CompleteGenericRequest(request, result);
}

void LowLevelVolumeContext::HandleLowLevelFSync(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelFSyncDir(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelGetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelSetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock, int sleep) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelBmap(fuse_req_t req, fuse_ino_t ino, size_t blocksize, uint64_t idx) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelIOCtl(fuse_req_t req, fuse_ino_t ino, unsigned int cmd, void *arg, struct fuse_file_info *fi, unsigned flags, const void *in_buf, size_t in_bufsz, size_t out_bufsz) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelPoll(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct fuse_pollhandle *ph) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelWriteBuf(fuse_req_t req, fuse_ino_t ino, struct fuse_bufvec *bufv, off_t off, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelRetrieveReply(fuse_req_t req, void *cookie, fuse_ino_t ino, off_t offset, struct fuse_bufvec *bufv) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelFLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, int op) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelFAllocate(fuse_req_t req, fuse_ino_t ino, int mode, off_t offset, off_t length, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelLSeek(fuse_req_t req, fuse_ino_t ino, off_t off, int whence, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelTmpFile(fuse_req_t req, fuse_ino_t parent, mode_t mode, struct fuse_file_info *fi) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelStatX(fuse_req_t req, fuse_ino_t ino, int flags, int mask, struct fuse_file_info *fi) { /* TODO */ }

// Not supported
void LowLevelVolumeContext::HandleLowLevelReadLink(fuse_req_t req, fuse_ino_t ino) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelMakeNode(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode, dev_t rdev) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelSymLink(fuse_req_t req, const char *link, fuse_ino_t parent, const char *name) { /* TODO */ }
void LowLevelVolumeContext::HandleLowLevelLink(fuse_req_t req, fuse_ino_t ino, fuse_ino_t newparent, const char *newname) { /* TODO */ }

ApiResult Fuse_LowLevel_CompleteLookupRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat)
{
	return GetLowLevelContext(handle)->CompleteLookupRequest(request, result, stat);
}

ApiResult Fuse_LowLevel_CompleteGetAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat)
{
	return GetLowLevelContext(handle)->CompleteGetAttributesRequest(request, result, stat);
}

ApiResult Fuse_LowLevel_CompleteSetAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat)
{
	return GetLowLevelContext(handle)->CompleteSetAttributesRequest(request, result, stat);
}

ApiResult Fuse_LowLevel_CompleteOpenRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoOpenResponse *response)
{
	return GetLowLevelContext(handle)->CompleteOpenRequest(request, result, response);
}

ApiResult Fuse_LowLevel_CompleteCreateRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoCreateResponse *response)
{
	return GetLowLevelContext(handle)->CompleteCreateRequest(request, result, response);
}

ApiResult Fuse_LowLevel_CompleteReadRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoReadResponse *response)
{
	return GetLowLevelContext(handle)->CompleteReadRequest(request, result, response);
}

ApiResult Fuse_LowLevel_CompleteReadDirRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoReadDirResponse *response)
{
	return GetLowLevelContext(handle)->CompleteReadDirRequest(request, result, response);
}

ApiResult Fuse_LowLevel_CompleteSetExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result)
{
	return GetLowLevelContext(handle)->CompleteSetExtendedAttributeRequest(request, result);
}

ApiResult Fuse_LowLevel_CompleteGetExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *response)
{
	return GetLowLevelContext(handle)->CompleteGetExtendedAttributeRequest(request, result, response);
}

ApiResult Fuse_LowLevel_CompleteRemoveExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result)
{
	return GetLowLevelContext(handle)->CompleteRemoveExtendedAttributeRequest(request, result);
}

ApiResult Fuse_LowLevel_CompleteReleaseRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result)
{
	return GetLowLevelContext(handle)->CompleteReleaseRequest(request, result);
}

ApiResult Fuse_LowLevel_CompleteMkDirRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat)
{
	return GetLowLevelContext(handle)->CompleteMkDirRequest(request, result, stat);
}

ApiResult Fuse_LowLevel_CompleteWriteRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, size_t bytesWritten)
{
	return GetLowLevelContext(handle)->CompleteWriteRequest(request, result, bytesWritten);
}

ApiResult Fuse_LowLevel_CompleteGenericRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result)
{
	return GetLowLevelContext(handle)->CompleteGenericRequest(request, result);
}

ApiResult Fuse_LowLevel_CompleteStatFSRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_StatFsInfo *info)
{
	return GetLowLevelContext(handle)->CompleteStatFSRequest(request, result, info);
}

ApiResult Fuse_LowLevel_CompleteListXAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *readResponse)
{
	return GetLowLevelContext(handle)->CompleteListXAttributesRequest(request, result, readResponse);

}

ApiResult Fuse_LowLevel_CompleteCopyFileRangeRequest(THANDLE_TYPE handle, fuse_req_t request, IoResult result, size_t bytesWritten)
{
	return GetLowLevelContext(handle)->CompleteCopyFileRangeRequest(request, result, bytesWritten);
}
