/**
 * @file HapticsView.axaml.cs
 * @author Xein
 * @date 04 Jul 2026
 * @brief Code-behind of the Haptics Editor
 * @ingroup api_ext_input
 */

using Avalonia.Controls;

namespace editor.Haptics;

/**
 * @brief The Haptics Editor's panel, everything it does is in HapticsViewModel
 * @ingroup api_ext_input
 */
public partial class HapticsView : UserControl {
	public HapticsView() {
		InitializeComponent();
	}
}
