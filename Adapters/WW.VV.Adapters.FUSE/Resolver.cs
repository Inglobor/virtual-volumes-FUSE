using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Logging.Abstractions;
using Microsoft.Win32;

using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Runtime.Loader;
using System.Runtime.Versioning;
using System.Text;
using System.Threading.Tasks;

using WW.VV.Adapters.Common;
using WW.VV.Common.Configuration;
using WW.VV.Common.Paths;
using WW.VV.Core.APIs;

namespace WW.VV.Adapters.FUSE
{
    [UnsupportedOSPlatform("windows")]
    public sealed class Resolver : AdapterResolverBase
    {
        public Resolver():
            this(NullLogger.Instance)
        {
        }

        public Resolver(ILogger logger)
        {
        }

        public override IVirtualVolume? TryCreateVolume(AdapterConfiguration configuration, IAdapterVolume innerVolume, string path, IObjectNameProvider? objectNameProvider, List<IDisposable> hackOwnedDisposables, ILoggerFactory loggerFactory)
        {
            if (configuration != null && configuration is not WW.VV.Adapters.FUSE.Common.FuseAdapterConfiguration)
            {
                return null;
            }

            if (Environment.OSVersion.Platform == PlatformID.Win32NT)
            {
                // This does not work on Windows :shrug:
                return null;
            }

            if (objectNameProvider == null)
            {
                throw new InvalidOperationException($"ObjectNameProvider is not set.");
            }

            Adapter adapter = Adapter.ConstructAdapter(path, innerVolume, objectNameProvider, null, loggerFactory);

            adapter.WaitForInit();

            IVirtualVolume m_Volume = new VirtualVolume(adapter, hackOwnedDisposables);

            return m_Volume;
        }

        public override void RegisterSerializationTypes(DynamicTypeRegistry context)
        {
            context.AddType(typeof(AdapterConfiguration), typeof(WW.VV.Adapters.FUSE.Common.FuseAdapterConfiguration));
        }

        public override void BindLoadContext(AssemblyLoadContext loadContext)
        {
            // Not expected to be needed on Mac/Linux
            // loadContext.Resolving += AssemblyResolving;
        }

        private Assembly? AssemblyResolving(AssemblyLoadContext context, AssemblyName name)
        {
            return null;
        }
    }
}
