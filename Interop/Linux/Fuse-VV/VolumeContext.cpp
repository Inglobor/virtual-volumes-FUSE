#include "Core.h"
#include "VolumeContext.h"
#include "Helpers.h"
#include "Logging.h"

#include <iostream>
#include <string>

#include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>

extern struct fuse_operations s_FuseCallbacks_VolumeContext;

ApiResult VolumeContext::BindApi(char const * const mountPath, T_Fuse_Api *callbacks)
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
		fuse_opt_add_arg(&args, "-d"); 
	}

	if (((uint) m_FuseFlags & (uint) FuseFlags::PerThreadDeviceDescriptor) == (uint) FuseFlags::PerThreadDeviceDescriptor)
	{
		// TODO: This does not work even in Linux
		// fuse_opt_add_arg(&args, "-o"); 
		// fuse_opt_add_arg(&args, "clone_fd"); 
	}

	fuse_opt_add_arg(&args, "-o"); 
	fuse_opt_add_arg(&args, "allow_other"); 

	if (((uint) m_FuseFlags & (uint) FuseFlags::DefaultPermissions) == (uint) FuseFlags::DefaultPermissions)
	{
		Log(LogLevel::Info, "Setting `default_permissions`");

		fuse_opt_add_arg(&args, "-o"); 
		fuse_opt_add_arg(&args, "default_permissions"); 
	}

	// TODO Figure out where to get this to match kernel limit
#if defined(OS_OSX)
	fuse_opt_add_arg(&args, "-o"); 
	fuse_opt_add_arg(&args, "iosize=33554432"); 
#endif

	struct fuse_session *se = NULL;

	int ret = -1;
	int mountResult = 0;

	m_Fuse = fuse_new(&args, &s_FuseCallbacks_VolumeContext, sizeof(s_FuseCallbacks_VolumeContext), this);

	if (m_Fuse == nullptr)
	{
	 	LogError("VolumeContext::BindApi: fuse_new failed");

		ret = 3;
		goto err_out1;
	}

 	Log(LogLevel::Verbose, "VolumeContext::BindApi: mounting to '%s'...", mountPath);

	mountResult = fuse_mount(m_Fuse, mountPath);

	if (mountResult != 0) {

	 	LogError("BindApi: fuse_mount to '%s' failed: %d (0x%x)", mountPath, mountResult, mountResult);

		ret = 4;
		goto err_out2;
	}

	if (fuse_daemonize(true) != 0)
	{
	 	LogError("BindApi: fuse_daemonize failed");

		ret = 5;
		goto err_out3;
	}

	se = fuse_get_session(m_Fuse);

	if (fuse_set_signal_handlers(se) != 0) {
		LogError("BindApi: fuse_set_signal_handlers failed");

		ret = 6;
		goto err_out3;
	}
	Log(LogLevel::Verbose, "BindApi: fuse_main done");

	return ApiResult::Success;

// 	fuse_session_unmount(se);
err_out3:
	// fuse_remove_signal_handlers(se);
err_out2:
	// fuse_session_destroy(se);
err_out1:
	fuse_opt_free_args(&args);


	LogError("BindApi: fuse_main done, failed?: %x", ret);

	return ((ret > 0) ? ApiResult::Error : ApiResult::Success);
}

void VolumeContext::Initialize(FuseFlags flags, unsigned int uid, unsigned int gid)
{
	m_FuseFlags = flags;

	m_MountingUserUid = uid;
	m_MountingUserGid = gid;

	Log(LogLevel::Info, "Mounting user ID %d (group ID %d)", m_MountingUserUid, m_MountingUserGid);
}

ApiResult VolumeContext::ConfigureLogger(T_ModuleApi_LoggerCallback loggerCallback, LogLevel minimumLoggingLevel)
{
	m_Logger = loggerCallback;
	m_MinimumLoggingLevel = minimumLoggingLevel;

	return ApiResult::Success;
}

void VolumeContext::Log(LogLevel level, const char * format, ...)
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

void VolumeContext::Finalize()
{
}

ApiResult VolumeContext::PumpEvents()
{
	Log(LogLevel::Info, "Native: PumpEvents");

	// if (opts.singlethread)
	// int ret = fuse_loop(m_Fuse);

	struct fuse_loop_config *config = fuse_loop_cfg_create();

	fuse_loop_cfg_set_idle_threads(config, 32);
	fuse_loop_cfg_set_max_threads(config, 64);

	// struct fuse_loop_config config = { 0 };

	// I don't see this one -> I'm using older FUSE version apparently
	// TODO: Print FUSE version somewhere in volume init!
	// config.max_threads = 64;
	// config->max_idle_threads = 64;

	// int ret = fuse_loop_mt(m_Fuse, config);
	struct fuse_session *se = fuse_get_session(m_Fuse);
	int ret = fuse_session_loop_mt(se, config);

	fuse_loop_cfg_destroy(config);

	Log(LogLevel::Info, "Native: PumpEvents done (%x)", ret);

	return ApiResult::Success;
}

ApiResult VolumeContext::TerminateEventPump()
{
	Log(LogLevel::Verbose, "TerminateEventPump");

	struct fuse_session *se = NULL;

	se = fuse_get_session(m_Fuse);

	fuse_exit(m_Fuse);

	// Issue dummy IO operation to force the pump to end
	// TODO: Is this going to work with MT version of the pump?
	// FILE *fptr = fopen("/tmp/fuse/a", "r");

	// fclose(fptr);

	Log(LogLevel::Verbose, "TerminateEventPump done");

	return ApiResult::Success;
}

ApiResult VolumeContext::Unmount()
{
	Log(LogLevel::Verbose, "Unmount");

	struct fuse_session *se = NULL;

	se = fuse_get_session(m_Fuse);

	fuse_session_unmount(se);
	fuse_remove_signal_handlers(se);
	fuse_session_destroy(se);

	Log(LogLevel::Verbose, "Unmount done");
	
	return ApiResult::Success;
}

VolumeContext *CreateContext()
{
	return new VolumeContext();
}

VolumeContext *GetContext(THANDLE_TYPE &handle)
{
	return (VolumeContext *) handle;
}

void DestroyContext(THANDLE_TYPE &handle)
{
	delete (VolumeContext *) handle;
}
