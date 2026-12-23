/**
 * @file HapticsExtension.cs
 * @author Xein
 * @date 09 Dec 2026
 * @brief Entry point of toast-input's editor side
 * @ingroup api_ext_input
 */

using System.Runtime.InteropServices;
using editor.Assets.Types;
using editor.Extensions;

namespace editor.Haptics;

/**
 * @brief Signature of the native `toast_haptics_test`
 * @param toml  Contents of a `.thaptic` file
 *
 * @ingroup api_ext_input
 */
[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
public delegate void HapticsTest([MarshalAs(UnmanagedType.LPUTF8Str)] string toml);

/**
 * @brief Registers the Haptic Effect asset type and the Haptics Editor
 * @ingroup api_ext_input
 */
public sealed class HapticsExtension : IEditorExtension {
	public static IEditorHost? Host { get; private set; }

	/**
	 * @brief Adds the asset type and the tool
	 * @param host  The editor
	 */
	public void Register(IEditorHost host) {
		Host = host;
		host.AddAssetType(new HapticAsset());
		host.AddToastTool(new HapticsTool());
	}

	public void Unregister() => Host = null;
}
