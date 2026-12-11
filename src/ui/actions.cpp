#include "ui/main.h"

#include <algorithm>
#include <string>
#include <thread>

#include <wx/intl.h>
#include <wx/msgdlg.h>

namespace videam::ui {

    bool MainFrame::AddMediaFile(const std::string& path)
    {
        std::string error;
        if (!mediaLibrary_.addFile(path, error)) {
            wxMessageBox(
                ui::toWxString(error),
                _("Could not add"),
                wxOK | wxICON_ERROR,
                this
            );
            return false;
        }

        document_.isDirty = true;
        RefreshSourceTree();
        UpdateWindowTitle();

        return true;
    }

    bool MainFrame::RemoveMediaFile(const std::string& path)
    {
        if (!CanProceedUnlessComposing())
            return false;

        if (!mediaLibrary_.removeFile(path)) {
            wxMessageBox(
                _("The file is not in the library."),
                _("Could not remove"),
                wxOK | wxICON_ERROR,
                this
            );
            return false;
        }

        if (composition_.removeMediaFile(path))
            RefreshOutputTables();

        document_.isDirty = true;
        RefreshSourceTree();
        UpdateWindowTitle();

        return true;
    }

    void MainFrame::MoveSelectedSourceFile(bool moveUp)
    {
        const auto selectedSourceFiles = SelectedSourceFiles();
        if (selectedSourceFiles.size() != 1)
            return;

        const auto files = mediaLibrary_.files();
        const auto file = std::find(files.begin(), files.end(), selectedSourceFiles.front());
        const auto currentIndex = static_cast<std::size_t>(file - files.begin());

        if (file == files.end() || (moveUp && currentIndex == 0) || (!moveUp && currentIndex + 1 >= files.size()))
            return;

        const std::size_t newIndex = moveUp ? currentIndex - 1 : currentIndex + 1;
        if (!mediaLibrary_.moveFile(selectedSourceFiles.front(), newIndex))
            return;

        document_.isDirty = true;
        RefreshSourceTree();
        SelectSourceFile(selectedSourceFiles.front(), false);

        UpdateMoveButtons();
        UpdateWindowTitle();
    }

    void MainFrame::MoveSelectedTrack(bool moveUp)
    {
        const auto selectedTracks = SelectedOutputTracks();
        if (selectedTracks.size() != 1)
            return;

        const auto [mediaType, index] = selectedTracks.front();
        if ((moveUp && index == 0) || (!moveUp && index + 1 >= composition_.tracksFor(mediaType).size()))
            return;

        const std::size_t newIndex = moveUp ? index - 1 : index + 1;
        if (!composition_.moveTrack(mediaType, index, newIndex))
            return;

        document_.isDirty = true;
        RefreshOutputTables();
        SelectOutputTrack(mediaType, newIndex);

        UpdateMoveButtons();
        UpdateWindowTitle();
    }

    void MainFrame::AddSelectedStreams()
    {
        const auto selectedStreams = SelectedSourceStreams();
        if (selectedStreams.empty()) {
            wxMessageBox(
                _("Select a file or track from the library."),
                _("Could not add"),
                wxOK | wxICON_INFORMATION,
                this
            );
            return;
        }

        for (const auto* stream : selectedStreams) {
            std::string error;
            if (!composition_.addTrack(*stream, error))
                wxMessageBox(
                    ui::toWxString(error),
                    _("Could not add"),
                    wxOK | wxICON_INFORMATION,
                    this
                );
            else
                document_.isDirty = true;
        }

        RefreshOutputTables();
        UpdateWindowTitle();
    }

    void MainFrame::RemoveSelectedTracks()
    {
        bool removedAny = false;
        auto selectedTracks = SelectedOutputTracks();
        std::sort(selectedTracks.rbegin(), selectedTracks.rend());
        for (const auto& [mediaType, index] : selectedTracks)
            removedAny = composition_.removeTrack(mediaType, index) || removedAny;

        if (!removedAny) {
            wxMessageBox(
                _("Select one or more tracks from the composition."),
                _("Could not remove"),
                wxOK | wxICON_INFORMATION,
                this
            );
            return;
        }

        document_.isDirty = true;
        RefreshOutputTables();
        UpdateWindowTitle();
    }

    void MainFrame::StartCompositionOperation(const std::string& outputPath, CompositionOperationType type)
    {
        if (compositionState_.isRunning)
            return;

        compositionState_.isRunning = true;
        compositionState_.type = type;

        StartCompositionProgress(type);

        compositionThread_ = std::thread([this, composition = composition_, outputPath]() {
            const auto onWritingStarted = [this]() {
                auto* update = new wxThreadEvent(wxEVT_THREAD, ui::ids::compositionWritingStarted);
                wxQueueEvent(this, update);
            };
            std::string error;
            const bool succeeded = composition.compose(outputPath, error, onWritingStarted);
            auto* completion = new wxThreadEvent(wxEVT_THREAD, ui::ids::compositionOperationCompleted);
            completion->SetInt(succeeded ? 1 : 0);
            completion->SetString(ui::toWxString(error));
            wxQueueEvent(this, completion);
        });
    }

    void MainFrame::FinishCompositionOperation(bool succeeded, const wxString& error)
    {
        if (compositionThread_.joinable())
            compositionThread_.join();

        compositionState_.isRunning = false;
        if (compositionState_.type == CompositionOperationType::Preview)
            FinishPreview(succeeded, error);
        else
            FinishExport(succeeded, error);
        FinishCompositionProgress();
    }

    void MainFrame::FinishPreview(bool succeeded, const wxString& error)
    {
        const wxString previewPath = ui::toWxString(CompositionState::PreviewOutputPath());
        if (!succeeded) {
            ClosePreview();
            wxMessageBox(
                ui::toWxString(error),
                _("Preview failed"),
                wxOK | wxICON_ERROR,
                this
            );
            return;
        }

        if (!OpenWithDefaultApplication(previewPath, _("preview"))) {
            ClosePreview();
            return;
        }

    }

    void MainFrame::FinishExport(bool succeeded, const wxString& error)
    {
        if (!succeeded) {
            wxMessageBox(
                ui::toWxString(error),
                _("Export failed"),
                wxOK | wxICON_ERROR,
                this
            );
            return;
        }

        wxMessageBox(
            _("The file was created successfully."),
            _("Export complete"),
            wxOK | wxICON_INFORMATION,
            this
        );
    }

}
