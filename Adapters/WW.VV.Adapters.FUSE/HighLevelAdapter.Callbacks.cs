using Microsoft.Extensions.Logging;

using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Text;

using WW.VV.Adapters.FUSE;
using WW.VV.Core;
using WW.VV.Core.APIs;
using static WW.VV.Adapters.FUSE.PInvoke;

namespace WW.VV.Adapters.FUSE
{
    partial class HighLevelAdapter
    {
        /// <summary>
        /// Fetches FSO attributes; FSO can be either file or folder. No existing handle allocation available.
        /// </summary>
        /// <param name="path">Logical path of the FSO to obtain.</param>
        /// <param name="stbuf"></param>
        /// <returns></returns>
        private int HandleCallback_GetAttributes(string path, ref ApiFsoStatInfo stbuf, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_GetAttributes: {Path}: {Valid}, {Tag}, {Flags}", path, fileInfo.Valid, fileInfo.ContextTag, fileInfo.Flags);

            if (fileInfo.Valid)
            {
                return (int) GetAttributesFromHandle(ref stbuf, ref fileInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                stbuf = default;

                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    m_Logger.LogTrace("X_getattrImpl: {Path} ({ObjectPath}): getting info without handle; could not obtain accessor, result is {Result}", path, objectPath, result.SystemErrorCode);

                    return SystemErrorCodeToOSErrorCode0(result.SystemErrorCode);
                }

                try
                {
                    return (int) GetAttributesFromAccessor(ref stbuf, ioRequestContext, accessor);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Open(string path, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Open: {Path}: {Flags}", path, fileInfo.Flags);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            Debug.Assert(fileInfo.Valid);

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);
                VoCreationDispositionX disposition = GetDispositionFromFuseFlags(fileInfo.Flags);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, FuseAccessFlagsToVolumeAccessFlags(fileInfo.Flags), VoShareModeX.Any, disposition, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                return HandleOpenViaAccessor(accessor, ref fileInfo, result);
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Create(string path, ApiFileAccessMode mode, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Create: {Path}: {Mode}", path, mode.ToString("x"));

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            // TODO: I should interpret the mode somehow

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.GenericRead | VoAccessFlags.GenericWrite, VoShareModeX.Any, VoCreationDispositionX.CreateNew, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                lock (m_AccessorLookup)
                {
                    fileInfo.ContextTag = m_NextAccessorId++;
                    m_AccessorLookup[(uint)fileInfo.ContextTag] = accessor;
                }

                return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private int HandleCallback_Read(string path, IntPtr buffer, nint size, nint offset, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Read: {Path}: {Off}+{Len}: {Flags}", path, offset, size, fileInfo.Flags);

            //Stopwatch sw = new();

            //m_Logger.LogInformation("HandleCallback_Read: {Path}: {Offset}+{Size} ({Now})", path, offset, size, DateTime.UtcNow);
            //sw.Start();

            Debug.Assert(fileInfo.Valid);

            if (fileInfo.Valid == false)
            {
                return -1 * (int) IoResult.ENOENT;
            }

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return -1 * (int) IoResult.ENOENT;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                var bufferAdapter = new BufferAdapter(buffer, size);
                SystemErrorCode result = accessor.Read((ulong)offset, ref bufferAdapter, (uint)size, out uint bytesRead, ioRequestContext);

                //sw.Stop();
                //m_Logger.LogInformation("HandleCallback_Read: {Path}: {Offset}+{Size} (done: {Duration} - {Now})", path, offset, size, sw.Elapsed, DateTime.UtcNow);

                if (result != SystemErrorCode.Success)
                {
                    return -1 * (int) SystemErrorCodeToOSErrorCode(result);
                }

                return (int)bytesRead;
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private int HandleCallback_Write(string path, IntPtr buffer, nint size, nint offset, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Write: {Path}: {Off}+{Len}: {Flags}", path, offset, size, fileInfo.Flags);

            Debug.Assert(fileInfo.Valid);

            if (fileInfo.Valid == false)
            { 
                return 0;
            }

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return 0;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                var bufferAdapter = new BufferAdapter(buffer, size);
                SystemErrorCode result = accessor.Write(false, false, (ulong) offset, ref bufferAdapter, (uint) size, out uint bytesWritten, ioRequestContext);

                if (result != SystemErrorCode.Success)
                {
                    return 0;
                }

                return (int) bytesWritten;
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_ReadDir(string path, IntPtr proxy, Fuse_FillDirectoryEntry filler, nint offset, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_ReadDir: {Path}", path);

            if (fileInfo.Valid && fileInfo.ContextTag != 0)
            {
                return ReadDirFromHandle(proxy, filler, offset, ref fileInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return ReadDirFromAccessor(ioRequestContext, proxy, accessor, filler, offset);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult ReadDirFromAccessor(IIoRequestContext ioRequestContext, IntPtr proxy, IVolumeObjectAccessor accessor, Fuse_FillDirectoryEntry filler, nint initialOffset)
        {
            // TODO: Use IORC
            List<VolumeObjectEnumInfo> infos = new();

            SystemErrorCode result = accessor.GetDirectoryEntries(infos, ioRequestContext);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': {Res}", accessor.Name, result);

            if (result != SystemErrorCode.Success)
            {
                return SystemErrorCodeToOSErrorCode(result);
            }

            infos.Sort(VolumeObjectEnumInfoNameComparer.Default);

            nint currentOffset = initialOffset;
            var enumTargets = infos.Skip((int) initialOffset);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': skipped {Skip}", accessor.Name, initialOffset);

            foreach (var entry in enumTargets)
            {
                ApiFsoStatInfo info = GetStatInfo(entry);

                m_Logger.LogTrace("ReadDirFromAccessor: processing child '{Name}' (inode {Id})", entry.Name, info.INodeNumber);

                bool hasFreeSpace = filler(proxy, entry.Name, ref info, 1 + currentOffset++);

                if (hasFreeSpace == false)
                {
                    m_Logger.LogTrace("ReadDirFromAccessor: has free space: nope'");

                    break;
                }
            }

            return SystemErrorCodeToOSErrorCode(SystemErrorCode.Success);
        }

        private IoResult ReadDirFromHandle(nint proxy, Fuse_FillDirectoryEntry filler, nint offset, ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return IoResult.ENOENT;
            }

            try
            {
                return ReadDirFromAccessor(ioRequestContext, proxy, accessor, filler, offset);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Truncate(string path, nint truncationOffset, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Truncate: {Path}: {Offset}", path, truncationOffset);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                if (fileInfo.Valid)
                {
                    IVolumeObjectAccessor? accessor;

                    lock (m_AccessorLookup)
                    {
                        // TODO: I should "add ref"; I should not own the lock for _long_ here.
                        m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
                    }

                    if (accessor == null)
                    {
                        return IoResult.ENOENT;
                    }

                    return SystemErrorCodeToOSErrorCode(accessor.SetEndOfFile((ulong)truncationOffset, ioRequestContext));
                }
                else
                {
                    CanonicObjectPath? objectPath = null;

                    try
                    {
                        VOAQueryResult result = default;

                        objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                        var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                        if (accessor == null)
                        {
                            return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                        }

                        try
                        {
                            return SystemErrorCodeToOSErrorCode(accessor.SetEndOfFile((ulong)truncationOffset, ioRequestContext));
                        }
                        finally
                        {
                            accessor.Release(ioRequestContext);
                        }
                    }
                    finally
                    {
                        ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                    }
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_MkDir(string path, ApiFileAccessMode mode)
        {
            m_Logger.LogTrace("HandleCallback_MkDir: {Path}: {Mode}", path, mode.ToString("x"));

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            // TODO: I should interpret the mode somehow

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.GenericRead | VoAccessFlags.GenericWrite, VoShareModeX.Any, VoCreationDispositionX.CreateNew, VoAccessorOptions.OpenDirectory, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                accessor.Release(ioRequestContext);

                return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_ChangeOwner(string path, ulong uid, ulong gid, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_ChangeOwner: {Path}", path);

            if (fileInfo.Valid)
            {
                return HandleCallback_ChangeOwner_Handle(path, uid, gid, ref fileInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadAttributes | VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return ChangeOwnerFromAccessor(ioRequestContext, accessor, uid, gid);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        private IoResult HandleCallback_ChangeOwner_Handle(string path, ulong uid, ulong gid, ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return IoResult.ENOENT;
            }

            try
            {
                return ChangeOwnerFromAccessor(ioRequestContext, accessor, uid, gid);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private static IoResult ChangeOwnerFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, ulong uid, ulong gid)
        {
            SecurityAttributes securityAttributes = new()
            {
                UserID = uid,
                GroupID = gid
            };

            return SystemErrorCodeToOSErrorCode(accessor.SetAttributes(ioRequestContext, FileAttributes.None, securityAttributes));
        }

        private IoResult HandleCallback_Unlink(string path)
        {
            m_Logger.LogTrace("HandleCallback_Unlink: {Path}", path);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.Delete, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                SystemErrorCode deleteResult = accessor.SetDeleteFileInformation(true, ioRequestContext);

                accessor.Release(ioRequestContext);

                return SystemErrorCodeToOSErrorCode(deleteResult);
            }
            catch (Exception error)
            {
                Logger.LogError("HandleCallback_Unlink: exception: {Message}", error.Message);
                
                throw;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Release(string path, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Release: {Path}", path);

            return ReleaseHandle(ref fileInfo);
        }

        private IoResult HandleCallback_Chmod(string path, ApiFileAccessMode mode, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_Chmod: {Path}", path);

            if (fileInfo.Valid)
            {
                return HandleCallback_Chmod_Handle(path, mode, ref fileInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadAttributes | VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return ChmodFromAccessor(ioRequestContext, accessor, mode);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Chmod_Handle(string path, ApiFileAccessMode mode, ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return IoResult.ENOENT;
            }

            try
            {
                return ChmodFromAccessor(ioRequestContext, accessor, mode);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private static IoResult ChmodFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor? accessor, ApiFileAccessMode mode)
        {
            SecurityAttributes securityAttributes = new()
            {
                TraditionalPermissions = ((PosixPermissions) mode) | PosixPermissions.Valid,
                UserID = SecurityAttributes.InvalidID,
                GroupID = SecurityAttributes.InvalidID
            };

            return SystemErrorCodeToOSErrorCode(accessor.SetAttributes(ioRequestContext, FileAttributes.None, securityAttributes));
        }

        private IoResult HandleCallback_UTimeNs(string path, ref ApiTimeInfo lastAccessTime, ref ApiTimeInfo lastModificationTime, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_UTimeNs: {Path}", path);

            if (fileInfo.Valid)
            {
                return HandleCallback_UTimeNs_Handle(ref lastAccessTime, ref lastModificationTime, ref fileInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return UTimeNsFromAccessor(ioRequestContext, accessor, ref lastAccessTime, ref lastModificationTime);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_UTimeNs_Handle(ref ApiTimeInfo lastAccessTime, ref ApiTimeInfo lastModificationTime, ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                return IoResult.ENOENT;
            }

            try
            {
                return UTimeNsFromAccessor(ioRequestContext, accessor, ref lastAccessTime, ref lastModificationTime);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private static IoResult UTimeNsFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, ref ApiTimeInfo lastAccessTime, ref ApiTimeInfo lastModificationTime)
        {
            return SystemErrorCodeToOSErrorCode(accessor.SetTimes(DateTime.MinValue, ApiTimeToSetTime(ref lastAccessTime), ApiTimeToSetTime(ref lastModificationTime), ioRequestContext));
        }

        private IoResult HandleCallback_OpenDir(string path, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("HandleCallback_OpenDir: {Path}: {Flags}", path, fileInfo.Flags);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            Debug.Assert(fileInfo.Valid);

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, FuseAccessFlagsToVolumeAccessFlags(fileInfo.Flags), VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.OpenDirectory, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                lock (m_AccessorLookup)
                {
                    fileInfo.ContextTag = m_NextAccessorId++;
                    m_AccessorLookup[(uint)fileInfo.ContextTag] = accessor;
                }

                return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_RmDir(string path)
        {
            m_Logger.LogTrace("HandleCallback_RmDir: {Path}", path);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.Delete, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.OpenDirectory, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                SystemErrorCode deleteResult = accessor.SetDeleteFileInformation(true, ioRequestContext);

                accessor.HandleCleanup(ioRequestContext);
                accessor.Release(ioRequestContext);

                return SystemErrorCodeToOSErrorCode(deleteResult);
            }
            catch (Exception error)
            {
                Logger.LogError("HandleCallback_Unlink: exception: {Message}", error.Message);

                throw;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_Rename(string path, string newPath, ApiRenameFlags flags)
        {
            m_Logger.LogTrace("HandleCallback_Rename: {Path} -> {NewPath}", path, newPath);

            bool replaceIfExists = ((flags & ApiRenameFlags.RENAME_NOREPLACE) == 0);
            
            if (((flags & ApiRenameFlags.RENAME_WHITEOUT) == ApiRenameFlags.RENAME_WHITEOUT) || ((flags & ApiRenameFlags.RENAME_EXCHANGE) == ApiRenameFlags.RENAME_EXCHANGE))
            {
                // Not supported
                return IoResult.EINVAL;
            }

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null, newObjectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);
                newObjectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, newPath, ioRequestContext.CanonicObjectNameCache);

                // TODO: Consider directory here? Do I need to?
                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.Delete | VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                SystemErrorCode deleteResult = accessor.Move(newObjectPath, replaceIfExists, ioRequestContext);

                accessor.Release(ioRequestContext);

                return SystemErrorCodeToOSErrorCode(deleteResult);
            }
            catch (Exception error)
            {
                Logger.LogError("HandleCallback_Unlink: exception: {Message}", error.Message);

                throw;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ioRequestContext.CanonicObjectNameCache.Release(newObjectPath);

                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        private IoResult HandleCallback_GetExtendedAttributeNames(string path, IntPtr buffer, nint bufferLength, out nint actualNameBufferLength)
        {
            actualNameBufferLength = default;

            m_Logger.LogTrace("HandleCallback_GetExtendedAttributeNames: {Path}", path);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadEA, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                List<string> eaNames = new();
                SystemErrorCode eaQueryResult = accessor.GetExtendedAttributeNames(eaNames, ioRequestContext);

                accessor.Release(ioRequestContext);

                if (eaQueryResult != SystemErrorCode.Success)
                {
                    return SystemErrorCodeToOSErrorCode(eaQueryResult);
                }

                // Compute EA name list length
                actualNameBufferLength = eaNames.Sum(ea => ea.Length + 1);

                if (bufferLength == 0)
                {
                    return IoResult.SUCCESS;
                }

                if (actualNameBufferLength > bufferLength)
                {
                    return IoResult.ERANGE;
                }

                // Print those names to the buffer
                IntPtr currentPtr = buffer;

                foreach (var ea in eaNames)
                {
                    // TODO: Encoding??
                    Marshal.Copy(Encoding.ASCII.GetBytes(ea), 0, currentPtr, ea.Length);
                    currentPtr += ea.Length;
                    Marshal.Copy(new byte[] { 0 }, 0, currentPtr, 1);
                    currentPtr += 1;
                }

                return IoResult.SUCCESS;
            }
            catch (Exception error)
            {
                m_Logger.LogError("HandleCallback_GetExtendedAttributeNames: exception: {Message}", error.Message);

                throw;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);

                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_GetExtendedAttributeValue(string path, string name, IntPtr buffer, nint bufferLength, out nint actualNameBufferLength)
        {
            actualNameBufferLength = default;

            m_Logger.LogTrace("HandleCallback_GetExtendedAttributeValue: {Path}: {Name}", path, name);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadEA, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    m_Logger.LogTrace("HandleCallback_GetExtendedAttributeValue: No accessor: {Res}", result.SystemErrorCode);

                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return GetExtendedAttributeValueViaAccessor(ioRequestContext, accessor, name, buffer, bufferLength, ref actualNameBufferLength);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            catch (Exception error)
            {
                m_Logger.LogError("HandleCallback_GetExtendedAttributeValue: exception: {Message}", error.Message);
                m_Volume2.Fail($"HandleCallback_GetExtendedAttributeValue: exception: {error}");

                // TODO: Return some internal error!
                return IoResult.EINVAL;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);

                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_SetExtendedAttributeValue(string path, string name, IntPtr buffer, nint bufferLength, XAttrFlags flags)
        {
            m_Logger.LogTrace("HandleCallback_SetExtendedAttributeValue: {Path}: {Name}", path, name);

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadEA, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return SetExtendedAttributeValueViaAccessor(ioRequestContext, accessor, name, buffer, bufferLength, flags);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            catch (Exception error)
            {
                m_Logger.LogError("HandleCallback_SetExtendedAttributeValue: exception: {Message}", error.Message);
                m_Volume2.Fail($"HandleCallback_SetExtendedAttributeValue: exception: {error}");

                // TODO: Return some internal error!
                return IoResult.EINVAL;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);

                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleCallback_RemoveExtendedAttribute(string path, string name)
        {
            m_Logger.LogTrace("HandleCallback_RemoveExtendedAttribute: {Path}: {Name}", path, name);

            //return IoResult.ENOSYS;

            var ioRequestContext = AcquireIoRequestContext();
            CanonicObjectPath? objectPath = null;

            try
            {
                VOAQueryResult result = new();

                objectPath = CanonicObjectPath.CreatePath(m_ObjectNameProvider, path, ioRequestContext.CanonicObjectNameCache);

                var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.ReadEA, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                if (accessor == null)
                {
                    return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                }

                try
                {
                    return RemoveExtendedAttributeViaAccessor(ioRequestContext, accessor, name);
                }
                finally
                {
                    accessor.Release(ioRequestContext);
                }
            }
            catch (Exception error)
            {
                m_Logger.LogError("HandleCallback_RemoveExtendedAttribute: exception: {Message}", error.Message);
                m_Volume2.Fail($"HandleCallback_RemoveExtendedAttribute: exception: {error}");

                // TODO: Return some internal error!
                return IoResult.EINVAL;
            }
            finally
            {
                ioRequestContext.CanonicObjectNameCache.Release(objectPath);

                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        
        private IoResult HandleCallback_Access(string path, ApiFileAccessMode mode)
        {
            if (m_DefaultAccess)
            {
                return IoResult.ENOSYS;
            }

            return IoResult.SUCCESS;
        }
    }
}