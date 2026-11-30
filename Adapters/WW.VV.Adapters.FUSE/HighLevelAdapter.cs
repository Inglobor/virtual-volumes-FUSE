using Microsoft.Extensions.Logging;

using System;
using System.Diagnostics;
using System.Net.Mime;
using System.Runtime.InteropServices;
using System.Text;

using WW.VV.Adapters.Common;
using WW.VV.Adapters.FUSE;
using WW.VV.Common;
using WW.VV.Common.Paths;

using static WW.VV.Adapters.FUSE.PInvoke;


namespace WW.VV.Adapters.FUSE
{
    // TODO: This is Linux/MacOS-only
    partial class HighLevelAdapter : Adapter
    {
        private IntPtr m_NativeHandle;

        private Fuse_HighLevelCallbacks m_Callbacks = new();

        private bool m_DefaultAccess;

        public HighLevelAdapter(string contentRoot, IAdapterVolume volume, IObjectNameProvider objectNameProvider/*, object? tag = null*/, ILogger? logger, ILoggerFactory? factory):
            base(contentRoot, volume, objectNameProvider, logger, factory)
        {
            FuseFlags fuseFlags = FuseFlags.None;

            if (RuntimeInformation.IsOSPlatform(OSPlatform.Linux))
            {
                // Not supported on Mac nor on Linux?
                // fuseFlags |= FuseFlags.PerThreadDeviceDescriptor;
            }

            // fuseFlags |= FuseFlags.FuseLibDebug;
            fuseFlags |= FuseFlags.DefaultPermissions;

            m_DefaultAccess = true;

            PInvoke.CreateVolume(out m_NativeHandle, fuseFlags, PInvoke.GetUid(), PInvoke.GetGid());
            // PInvoke.ConfigureVolumeLogger(m_NativeHandle, _onTraceInst, ApiLogLevel.Verbose);
            PInvoke.ConfigureVolumeLogger(m_NativeHandle, _onTraceInst, ApiLogLevel.Info);

            m_Logger.LogInformation("FUSE Adapter: Native initialized, binding API...");

            m_Callbacks.Open = HandleCallback_Open;
            m_Callbacks.Create = HandleCallback_Create;
            m_Callbacks.Read = HandleCallback_Read;
            m_Callbacks.Write = HandleCallback_Write;
            m_Callbacks.Truncate = HandleCallback_Truncate;
            m_Callbacks.ReadDir = HandleCallback_ReadDir;
            m_Callbacks.GetAttributes = HandleCallback_GetAttributes;
            m_Callbacks.MkDir = HandleCallback_MkDir;
            m_Callbacks.Release = HandleCallback_Release;
            m_Callbacks.ChangeOwner = HandleCallback_ChangeOwner;
            m_Callbacks.Unlink = HandleCallback_Unlink;
            m_Callbacks.Chmod = HandleCallback_Chmod;
            m_Callbacks.UTimeNs = HandleCallback_UTimeNs;
            m_Callbacks.RmDir = HandleCallback_RmDir;
            m_Callbacks.OpenDir = HandleCallback_OpenDir;
            m_Callbacks.Rename = HandleCallback_Rename;
            m_Callbacks.GetExtendedAttributeNames = HandleCallback_GetExtendedAttributeNames;
            m_Callbacks.GetExtendedAttributeValue = HandleCallback_GetExtendedAttributeValue;
            m_Callbacks.SetExtendedAttributeValue = HandleCallback_SetExtendedAttributeValue;
            m_Callbacks.RemoveExtendedAttribute = HandleCallback_RemoveExtendedAttribute;
            m_Callbacks.GetFileSystemStats = HandleCallback_GetFileSystemStats;
            m_Callbacks.CopyFileRange = HandleCallback_CopyFileRange;
            m_Callbacks.Access = HandleCallback_Access;

            ApiResult result = PInvoke.BindVolumeApi(m_NativeHandle, this.MountPath, ref m_Callbacks);

            if (result != ApiResult.Success)
            {
                throw new InvalidOperationException();
            }

            m_Logger.LogInformation("FUSE Adapter: API bound.");

            m_EventPumpThread = new Thread(EventPumpProc);
            m_EventPumpThread.Name = "FUSE event pump thread";
            m_EventPumpThread.Start();
        }

        private void EventPumpProc()
        {
            PInvoke.PumpVolumeEvents(m_NativeHandle);
        }

        private Thread? m_EventPumpThread;

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
            }

            PInvoke.TerminateVolumeEventPump(m_NativeHandle);

            Task dummyIO = Task.Run(() =>
            {
                try
                {
                    bool e = File.Exists(m_ContentRoot + "/x");
                     
                    Console.WriteLine($"{e}");
                }
                catch (Exception err)
                {
                    Console.WriteLine(err.Message);
                }
            });

            m_EventPumpThread?.Join();
            PInvoke.UnmountVolume(m_NativeHandle);

            dummyIO.Wait();

            PInvoke.FinalizeVolume(m_NativeHandle);
            m_NativeHandle = default;

            base.Dispose(disposing);
        }
    }
}