/**
 * @file HapticAsset.cs
 * @author Xein
 * @date 03 Jul 2026
 * @brief The Haptic Effect type in the Asset Browser
 * @ingroup api_ext_input
 */

// TODO(schema-uid): After the first asset-database rebuild, open
//   engine/assets/schemas/haptic.schema.json.meta, copy the 11-char UID, and paste it below
//   in place of the placeholder so that newly created .thaptic files embed the correct schema key.

using System.IO;
using System.Threading.Tasks;
using Lucide.Avalonia;

namespace editor.Assets.Types;

/**
 * @brief Tells the Asset Browser what a `.thaptic` file is and how to make one
 * @ingroup api_ext_input
 */
public sealed class HapticAsset : BaseAsset {
	public override string Type => "haptic";
	public override string Extension => ".thaptic";
	public override string DisplayName => "Haptic Effect";
	public override string ChipText => "HAPTIC";
	public override string ChipColor => "Yellow";
	public override LucideIconKind Icon => LucideIconKind.Vibrate;
	public override bool CanBeCreated => true;
	public override string Category => "Input";
	public override bool HasThumbnail => false;
	public override bool CanBeEdited => true;
	public override string EditorTool => "HapticsEditor";
	public override string SchemaPath => "core://schemas/haptic.schema.json";

	/**
	 * @brief Writes a new effect: both motors at half for 200 ms
	 * @param path  Real path of the new file
	 * @return Already completed
	 */
	public override Task CreateAsync(string path) {
		const string schemaUid = "QGNEV1Z6qEI";
		File.WriteAllText(path,
			$"# Toast Haptic Effect\n" +
			$"schema = \"{schemaUid}\"\n" +
			$"mode = \"standard\"\n" +
			$"priority = 0\n" +
			$"duration_ms = 200\n" +
			$"left = 0.5\n" +
			$"right = 0.5\n");
		return Task.CompletedTask;
	}
}
