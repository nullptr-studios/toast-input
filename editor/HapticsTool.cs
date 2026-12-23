/**
 * @file HapticsTool.cs
 * @author Xein
 * @date 09 Dec 2026
 * @brief The Haptics Editor as the editor sees it
 * @ingroup api_ext_input
 */

using System;
using System.Collections.Generic;
using System.IO;
using System.Threading.Tasks;
using Avalonia.Controls;
using editor.Assets;
using editor.Assets.Types;
using editor.Extensions;
using editor.Git;
using editor.Workspace;

namespace editor.Haptics;

/**
 * @brief Drawer tool that edits `.thaptic` files, a thin layer over HapticsViewModel
 *
 * @see @ref editor_ext_input
 *
 * @ingroup api_ext_input
 */
public sealed class HapticsTool : ToastTool {
	private const string UnsavedSuffix = "|unsaved";
	private HapticsViewModel? m_viewModel;
	private ToastAsset? m_pending;

	public override string Id => "haptics";
	public override IReadOnlyList<string> AssetTypes => ["haptic"];
	public override string Title => "Haptics Editor";
	public override string Icon => "Vibrate";

	public override Control CreateView() {
		m_viewModel = new HapticsViewModel { Id = Id, Title = Title, CanPin = false, CanFloat = false };
		var view = new HapticsView { DataContext = m_viewModel };
		if (m_pending is { } pending) {
			m_pending = null;
			OpenAsset(pending);
		}

		return view;
	}

	public override void OpenAsset(ToastAsset asset) {
		if (m_viewModel is null) {
			m_pending = asset;
			return;
		}

		if (asset.Definition is not BaseAsset definition) return;
		if (m_viewModel.IsDirty) {
			_ = OpenAfterConfirmAsync(m_viewModel, asset, definition);
			return;
		}

		m_viewModel.OpenFile(asset.Uid, asset.VirtualPath, definition, asset.ContentSourcePath);
	}

	/**
	 * @brief Opens an asset once the user has decided what to do with the unsaved effect
	 *
	 * Opening the file that's already open keeps the edits, they're newer than anything on disk.
	 *
	 * @param viewModel   Editor with unsaved changes
	 * @param asset       Asset to open
	 * @param definition  Its type
	 * @return Completes when it's open, or when the user canceled
	 */
	private static async Task OpenAfterConfirmAsync(HapticsViewModel viewModel, ToastAsset asset, BaseAsset definition) {
		if (viewModel.CurrentUid == asset.Uid) return;
		if (await viewModel.ConfirmCloseCurrentAsync())
			viewModel.OpenFile(asset.Uid, asset.VirtualPath, definition, asset.ContentSourcePath);
	}

	public override ToastDocument? Document => m_viewModel is { CurrentPath.Length: > 0 } vm ? new ToastDocument(vm.CurrentPath, vm.CurrentUid) : null;
	public override IAutosavable? Autosavable => m_viewModel;
	public override bool IsDirty => m_viewModel?.IsDirty ?? false;
	public override Task<bool> ConfirmClose() => m_viewModel?.ConfirmCloseCurrentAsync() ?? Task.FromResult(true);
	public override Task Save() => m_viewModel?.SaveCommand.ExecuteAsync(null) ?? Task.CompletedTask;

	/**
	 * @brief Remembers the open file across an extension rebuild
	 *
	 * Unsaved edits go to the file's autosave, so they also survive if the extension never comes back.
	 *
	 * @return `uid|path`, with #UnsavedSuffix after it when there are unsaved edits, or null when nothing is open
	 */
	public override string? SaveState() {
		if (m_viewModel is not { CurrentPath.Length: > 0 } vm) return null;
		var state = vm.CurrentUid + "|" + vm.CurrentPath;
		if (!vm.IsAutosaveDirty || vm.AutosaveFileName is not { } name) return state;

		var autosave = AutosaveService.VirtualPath(name);
		Directory.CreateDirectory(Path.GetDirectoryName(ProjectContext.Resolve(autosave))!);
		// the view model goes away right after this, so wait for the write
		vm.WriteAutosaveAsync(autosave).GetAwaiter().GetResult();
		return state + UnsavedSuffix;
	}

	/**
	 * @brief Opens the remembered file again, with the unsaved edits it had
	 * @param state  What SaveState() returned, ignored when that asset no longer exists
	 */
	public override void RestoreState(string? state) {
		if (state is null || m_viewModel is null) return;
		var unsaved = state.EndsWith(UnsavedSuffix, StringComparison.Ordinal);
		if (unsaved) state = state[..^UnsavedSuffix.Length];

		var split = state.IndexOf('|');
		if (split < 0) return;
		var uid = state[..split];
		var path = state[(split + 1)..];
		if (!AssetDatabase.TryResolve(uid, out _, out _) || GitLockGuard.DefinitionOf(path) is not { } definition) return;

		var autosave = unsaved ? AutosaveService.RealPath(uid, AssetTypeRegistry.GetExtension(path)) : null;
		m_viewModel.OpenFile(uid, path, definition, autosave);
	}
}
