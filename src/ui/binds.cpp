#include "ui/main.h"
#include "ui/languages.h"

#include "build_info.h"

#include "media/lib/ffmpeg.h"

#include <array>
#include <cstddef>
#include <string>

#include <wx/aboutdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/treectrl.h>
#include <wx/version.h>

namespace videam::ui {

    void MainFrame::BindEvents()
    {
        Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnClose, this);

        Bind(wxEVT_MENU, &MainFrame::OnNewProject, this, wxID_NEW);
        Bind(wxEVT_MENU, &MainFrame::OnOpenProject, this, wxID_OPEN);
        Bind(wxEVT_MENU, &MainFrame::OnSaveProject, this, wxID_SAVE);
        Bind(wxEVT_MENU, &MainFrame::OnSaveProjectAs, this, wxID_SAVEAS);
        Bind(wxEVT_MENU, &MainFrame::OnCloseProject, this, wxID_CLOSE);
        Bind(wxEVT_MENU, &MainFrame::OnAddMediaFiles, this, ui::ids::addMediaFiles);
        Bind(wxEVT_MENU, &MainFrame::OnExport, this, ui::ids::exportComposition);
        Bind(wxEVT_MENU, &MainFrame::OnExit, this, wxID_EXIT);
        Bind(wxEVT_MENU, &MainFrame::OnAbout, this, wxID_ABOUT);
        Bind(wxEVT_MENU, &MainFrame::OnChangeLanguage, this, ui::ids::languageBase, ui::ids::languageBase + ui::languageOptions.size()-1);

        Bind(wxEVT_BUTTON, &MainFrame::OnAddMediaFiles, this, ui::ids::addMediaFiles);
        Bind(wxEVT_BUTTON, &MainFrame::OnPreview, this, ui::ids::previewComposition);
        Bind(wxEVT_BUTTON, &MainFrame::OnExport, this, ui::ids::exportComposition);

        Bind(wxEVT_BUTTON, &MainFrame::OnMoveSelection, this, ui::ids::moveSelectionUp, ui::ids::moveSelectionDown);
        Bind(wxEVT_BUTTON, &MainFrame::OnAddSelected, this, ui::ids::addSelectedStreams);
        Bind(wxEVT_BUTTON, &MainFrame::OnRemoveSelected, this, ui::ids::removeSelectedTracks);
        Bind(wxEVT_BUTTON, &MainFrame::OnOutputTableExpanded, this, ui::ids::outputTableExpandedBase, ui::ids::outputTableExpandedBase + outputControls_.tables.size()-1);

        Bind(wxEVT_THREAD, &MainFrame::OnCompositionWritingStarted, this, ui::ids::compositionWritingStarted);
        Bind(wxEVT_THREAD, &MainFrame::OnCompositionOperationCompleted, this, ui::ids::compositionOperationCompleted);
    }

    void MainFrame::OnClose(wxCloseEvent& event)
    {
        if (ConfirmUnsavedChanges() && PrepareForClose())
            event.Skip();
        else
            event.Veto();
    }

    void MainFrame::OnNewProject(wxCommandEvent&)
    {
        if (ConfirmUnsavedChanges() && PrepareForClose())
            ResetProject();
    }

    void MainFrame::OnOpenProject(wxCommandEvent&)
    {
        if (ConfirmUnsavedChanges() && PrepareForClose()) {
            wxFileDialog dialog(this,
                _("Open Videam project"),
                wxEmptyString, wxEmptyString,
                _("Videam projects (*.vproj)|*.vproj"),
                wxFD_OPEN | wxFD_FILE_MUST_EXIST
            );
            if (dialog.ShowModal() != wxID_OK)
                return;
            const std::string path = ui::toStdString(dialog.GetPath());

            if (LoadProject(path))
            {
                UpdateWindowTitle();
                RefreshSourceTree();
                RefreshOutputTables();
            }
        }
    }

    void MainFrame::OnSaveProject(wxCommandEvent&)
    {
        SaveProject();
    }

    void MainFrame::OnSaveProjectAs(wxCommandEvent&)
    {
        SaveProjectAs();
    }

    void MainFrame::OnCloseProject(wxCommandEvent&)
    {
        if (ConfirmUnsavedChanges() && PrepareForClose())
            ResetProject();
    }

    void MainFrame::OnExit(wxCommandEvent&)
    {
        Close(true);
    }

    void MainFrame::OnAbout(wxCommandEvent&)
    {
        wxAboutDialogInfo information;
        information.SetName(ui::toWxString(VIDEAM_NAME));
        information.SetVersion(ui::toWxString(VIDEAM_VERSION));
        information.SetCopyright("Copyright (C) 2026 Javier Mellado Sánchez");
        information.SetLicense(WxFormat(
            _("Licensed under the GNU General Public License, version 3. You may redistribute and modify this program under its terms. "
              "It comes WITHOUT ANY WARRANTY. See LICENSE or %s for the full license."),
            "https://www.gnu.org/licenses/gpl-3.0.html"
        ));
        wxString description = wxGetTranslation(ui::toWxString(VIDEAM_DESCRIPTION));
        description += "\n";
        description += _("\nwxWidgets version: ");
        description += wxVERSION_STRING;
        description += _("\nFFmpeg version: ");
        description += ui::toWxString(media::lib::ffmpegVersion());
        information.SetDescription(description);
        information.SetWebSite(ui::toWxString(VIDEAM_HOMEPAGE_URL));
        wxAboutBox(information, this);
    }

    void MainFrame::OnChangeLanguage(wxCommandEvent& event)
    {
        const auto languageIndex = static_cast<std::size_t>(event.GetId() - ui::ids::languageBase);
        const auto& language = ui::languageOptions[languageIndex];
        wxString savedLanguage;
        if (config_->Read("Language", &savedLanguage) && savedLanguage == language.code)
            return;

        if (!config_->Write("Language", ui::toWxString(language.code)) || !config_->Flush()) {
            wxMessageBox(
                _("Could not save the language preference."),
                _("Language"),
                wxOK | wxICON_ERROR,
                this
            );
            return;
        }

        wxMessageBox(
            _("Restart Videam to apply the language change."),
            _("Language"),
            wxOK | wxICON_INFORMATION,
            this
        );
    }

    void MainFrame::OnAddMediaFiles(wxCommandEvent&)
    {
        wxFileDialog dialog(this,
            _("Add media files"),
            wxEmptyString, wxEmptyString,
            _("All files (*.*)|*.*"),
            wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE
        );
        if (dialog.ShowModal() != wxID_OK)
            return;

        wxArrayString paths;
        dialog.GetPaths(paths);
        for (const auto& path : paths)
            AddMediaFile(ui::toStdString(path));
    }

    void MainFrame::OnPreview(wxCommandEvent&)
    {
        if (ValidateForCompose() && ClosePreview())
            StartCompositionOperation(CompositionState::PreviewOutputPath(), CompositionOperationType::Preview);
    }

    void MainFrame::OnExport(wxCommandEvent&)
    {
        if (ValidateForCompose())
        {
            constexpr std::array<const char*, 6> outputExtensions = {
                "mkv"
            };
            wxFileDialog dialog(this,
                _("Save composition"),
                wxEmptyString,
                _("composition"),
                ui::toWxString(
                    _("Matroska (*.mkv)|*.mkv|")
                ),
                wxFD_SAVE
            );
            if (dialog.ShowModal() != wxID_OK)
                return;
            wxFileName outputFile(dialog.GetPath());
            if (outputFile.GetExt().empty()) {
                outputFile.SetExt(ui::toWxString(outputExtensions[dialog.GetFilterIndex()] ));
            }

            StartCompositionOperation(ui::toStdString(outputFile.GetFullPath()), CompositionOperationType::Export);
        }
    }

    void MainFrame::OnMoveSelection(wxCommandEvent& event)
    {
        const bool moveUp = event.GetId() == ui::ids::moveSelectionUp;
        if (moveControls_.target == MoveControls::Target::LibraryFiles)
            MoveSelectedSourceFile(moveUp);
        else if (moveControls_.target == MoveControls::Target::OutputTracks)
            MoveSelectedTrack(moveUp);
    }

    void MainFrame::OnOutputTableExpanded(wxCommandEvent& event)
    {
        const auto tableIndex = static_cast<std::size_t>(event.GetId() - ui::ids::outputTableExpandedBase);
        ExpandOutputTable(tableIndex);
    }

    void MainFrame::OnAddSelected(wxCommandEvent&)
    {
        AddSelectedStreams();
    }

    void MainFrame::OnRemoveSelected(wxCommandEvent&)
    {
        RemoveSelectedTracks();
    }

    void MainFrame::OnCompositionWritingStarted(wxThreadEvent& event)
    {
        ShowCompositionWritingStarted();
    }

    void MainFrame::OnCompositionOperationCompleted(wxThreadEvent& event)
    {
        FinishCompositionOperation(event.GetInt() != 0, event.GetString());
    }

    void MainFrame::OnSourceTreeSelectionChanged(wxTreeEvent& event)
    {
        DeselectSourceStreamMetadata(event.GetItem());
        moveControls_.target = SelectedSourceFiles().empty()
            ? MoveControls::Target::None
            : MoveControls::Target::LibraryFiles;
        UpdateMoveButtons();
        event.Skip();
    }

    void MainFrame::OnSourceTreeContextMenu(wxTreeEvent& event)
    {
        const auto* itemData = PrepareSourceContextMenu(event.GetItem());
        if (!itemData)
            return;

        wxMenu menu;
        menu.Append(wxID_ADD, _("Add to composition"));
        menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
            AddSelectedStreams();
        }, wxID_ADD);
        if (itemData->type == ui::SourceItemDataType::MediaFile) {
            const std::string path = itemData->mediaFile;
            menu.Append(ui::ids::removeMediaFile, _("Remove from available media files"));
            menu.Bind(wxEVT_MENU, [this, path](wxCommandEvent&) {
                RemoveMediaFile(path);
            }, ui::ids::removeMediaFile);
            menu.AppendSeparator();
            menu.Append(ui::ids::showMediaFile, _("Show in file manager"));
            menu.Bind(wxEVT_MENU, [this, path](wxCommandEvent&) {
                const wxString folder = wxFileName(ui::toWxString(path)).GetPath();
                OpenWithDefaultApplication(folder, _("folder"));
            }, ui::ids::showMediaFile);
            menu.Append(ui::ids::openMediaFile, _("Open"));
            menu.Bind(wxEVT_MENU, [this, path](wxCommandEvent&) {
                const wxString mediaFile = ui::toWxString(path);
                OpenWithDefaultApplication(mediaFile, _("file"));
            }, ui::ids::openMediaFile);
        }

        PopupMenu(&menu);
    }

    void MainFrame::OnOutputTablesSelected(wxListEvent& event)
    {
        auto* selectedTable = static_cast<ui::OutputTable*>(event.GetEventObject());
        const auto* selectedRowData = selectedTable->GetRowData(event.GetIndex());
        if (selectedRowData) {
            DeselectOtherOutputSelections(selectedTable);
            const auto mediaType = media::mediaTypeFor(static_cast<std::size_t>(selectedTable->GetId() - ui::ids::outputTableBase));
            const auto& tracks = composition_.tracksFor(mediaType);
            if (selectedRowData->index < tracks.size()) {
                const auto& stream = tracks[selectedRowData->index].stream;
                SelectSourceStream(stream.file, stream.index, true);
            }
            moveControls_.target = MoveControls::Target::OutputTracks;
        }
        else
            moveControls_.target = MoveControls::Target::None;
        UpdateMoveButtons();
    }

    void MainFrame::OnOutputTablesDeselected(wxListEvent&)
    {
        UpdateMoveButtons();
    }

    void MainFrame::OnOutputTablesContextMenu(wxListEvent& event)
    {
        auto* table = static_cast<ui::OutputTable*>(event.GetEventObject());
        const auto* rowData = PrepareOutputContextMenu(table, event.GetIndex());
        if (!rowData)
            return;

        const auto mediaType = media::mediaTypeFor(static_cast<std::size_t>(table->GetId() - ui::ids::outputTableBase));
        const auto index = rowData->index;
        wxMenu menu;
        if (composition_.getDefault(mediaType) != index) {
            menu.Append(ui::ids::setDefaultTrack, _("Set as default"));
            menu.AppendSeparator();
            menu.Bind(wxEVT_MENU, [this, mediaType, index](wxCommandEvent&) {
                if (composition_.setDefault(mediaType, index)) {
                    document_.isDirty = true;
                    RefreshOutputTables();
                    UpdateWindowTitle();
                }
            }, ui::ids::setDefaultTrack);
        }
        menu.Append(ui::ids::removeTrack, _("Remove from composition"));
        menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
            RemoveSelectedTracks();
        }, ui::ids::removeTrack);

        PopupMenu(&menu);
    }

    void MainFrame::OnActivateTrack(wxListEvent& event)
    {
        if (compositionState_.isRunning)
            return;

        auto* table = static_cast<ui::OutputTable*>(event.GetEventObject());
        PrepareOutputTrackEditCell(table, event.GetIndex());
    }

}
