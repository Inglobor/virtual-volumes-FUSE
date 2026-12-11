#include "Core.h"
#include "VolumeContext.h"
#include "LowLevelVolumeContext.h"
#include "Logging.h"

ApiResult Initialize()
{
	return ApiResult::Success;
}

ApiResult ConfigureLogger(T_ModuleApi_LoggerCallback globalLoggerCallback, LogLevel level)
{
	SetGlobalLoggerCallback(globalLoggerCallback);
	SetGlobalMinimumLogLevel(level);

	return ApiResult::Success;
}

ApiResult Finalize()
{
	SetGlobalLoggerCallback(nullptr);

	return ApiResult::Success;
}

ApiResult CreateVolume(THANDLE_TYPE *handle, FuseFlags flags, unsigned int uid, unsigned int gid)
{
	*handle = (THANDLE_TYPE) CreateContext();

	if (*handle == 0)
	{
		return ApiResult::Error;
	}

	GetContext(*handle)->Initialize(flags, uid, gid);

	Log(LogLevel::Debug, "Volume initializing!");

	return ApiResult::Success;
}

ApiResult ConfigureVolumeLogger(THANDLE_TYPE handle, T_ModuleApi_LoggerCallback loggerCallback, LogLevel level)
{
	return GetContext(handle)->ConfigureLogger(loggerCallback, level);
}

ApiResult BindVolumeApi(THANDLE_TYPE handle, char const * const mountPath, T_Fuse_Api *callbacks)
{
	return GetContext(handle)->BindApi(mountPath, callbacks);
}

ApiResult PumpVolumeEvents(THANDLE_TYPE handle)
{
	return GetContext(handle)->PumpEvents();
}

ApiResult TerminateVolumeEventPump(THANDLE_TYPE handle)
{
	return GetContext(handle)->TerminateEventPump();
}

ApiResult UnmountVolume(THANDLE_TYPE handle)
{
	return GetContext(handle)->Unmount();
}

ApiResult FinalizeVolume(THANDLE_TYPE handle)
{
	GetContext(handle)->Finalize();
	DestroyContext(handle);

	return ApiResult::Success;
}

ApiResult CreateLowLevelVolume(FuseFlags flags, T_ModuleApi_LoggerCallback loggerCallback, unsigned int uid, unsigned int gid, LogLevel level, THANDLE_TYPE *handle)
{
	*handle = (THANDLE_TYPE) CreateLowLevelContext();

	if (*handle == 0)
	{
		return ApiResult::Error;
	}

	GetLowLevelContext(*handle)->Initialize(flags, loggerCallback, uid, gid, level);

	Log(LogLevel::Debug, "Volume initializing!");

	return ApiResult::Success;
}

ApiResult BindLowLevelVolumeApi(THANDLE_TYPE handle, char const * const mountPath, T_Fuse_LowLevelApi *callbacks)
{
	return GetLowLevelContext(handle)->BindApi(mountPath, callbacks);
}

ApiResult PumpLowLevelVolumeEvents(THANDLE_TYPE handle, unsigned int maxIdleThreads, unsigned int maxThreads, int cloneFd)
{
	return GetLowLevelContext(handle)->PumpEvents(maxIdleThreads, maxThreads, cloneFd);
}

ApiResult UnmountLowLevelVolume(THANDLE_TYPE handle)
{
	return GetLowLevelContext(handle)->Unmount();
}

ApiResult TerminateLowLevelVolumeEventPump(THANDLE_TYPE handle)
{
	return GetLowLevelContext(handle)->TerminateEventPump();
}

ApiResult FinalizeLowLevelVolume(THANDLE_TYPE handle)
{
	GetLowLevelContext(handle)->Finalize();
	DestroyLowLevelContext(handle);

	return ApiResult::Success;
}

ApiResult ReportStats(THANDLE_TYPE handle)
{
	GetLowLevelContext(handle)->ReportStats();

	return ApiResult::Success; 
}
