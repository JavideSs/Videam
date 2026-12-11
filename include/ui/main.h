#pragma once

#include "media/composition.h"
#include "media/library.h"
#include "media/stream.h"
#include "document/fileconfig.h"
#include "ui/customWx.h"
#include "ui/languages.h"
#include "ui/streamDataWx.h"

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <wx/button.h>
#include <wx/config.h>
#include <wx/defs.h>
#include <wx/event.h>
#include <wx/filename.h>
#include <wx/frame.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/string.h>
#include <wx/treectrl.h>
#include <wx/utils.h>
#include <wx/window.h>

namespace videam::ui {

        namespace ids {
            // Widget identifiers
            inline constexpr int sourceTableBase = wxID_HIGHEST + 1;
            inline constexpr int outputTableBase = wxID_HIGHEST + 2; // Uses three IDs.
            inline constexpr int outputTableExpandedBase = wxID_HIGHEST + 5; // Uses three IDs.
            inline constexpr int compositionProgress = wxID_HIGHEST + 8;

            // Command/event identifiers
            inline constexpr int addMediaFiles = wxID_HIGHEST + 9;
            inline constexpr int previewComposition = wxID_HIGHEST + 10;
            inline constexpr int exportComposition = wxID_HIGHEST + 11;
            inline constexpr int moveSelectionUp = wxID_HIGHEST + 12;
            inline constexpr int moveSelectionDown = wxID_HIGHEST + 13;
            inline constexpr int addSelectedStreams = wxID_HIGHEST + 14;
            inline constexpr int removeSelectedTracks = wxID_HIGHEST + 15;

            inline constexpr int showMediaFile = wxID_HIGHEST + 16;
            inline constexpr int openMediaFile = wxID_HIGHEST + 17;
            inline constexpr int removeMediaFile = wxID_HIGHEST + 18;
            inline constexpr int setDefaultTrack = wxID_HIGHEST + 19;
            inline constexpr int removeTrack = wxID_HIGHEST + 20;

            // Composition worker events
            inline constexpr int compositionWritingStarted = wxID_HIGHEST + 21;
            inline constexpr int compositionOperationCompleted = wxID_HIGHEST + 22;

            // Language.
            inline constexpr int languageBase = wxID_HIGHEST + 23; // Uses one ID per language option.

            inline constexpr int firstFreeId = languageBase + 1;
        }

    class MainFrame : public wxFrame {
        public:
            explicit MainFrame(std::unique_ptr<wxConfig> config);
            ~MainFrame() override;

            bool AddMediaFile(const std::string& path);
            bool RemoveMediaFile(const std::string& path);

        private:
            std::unique_ptr<wxConfig> config_;

            media::MediaLibrary mediaLibrary_;
            media::Composition composition_;
            ProjectDocument document_;

            enum class CompositionOperationType { Preview, Export };
            struct CompositionState {
                bool isRunning = false;
                CompositionOperationType type = CompositionOperationType::Export;

                static std::string PreviewOutputPath()
                {
                    wxFileName previewFile(wxFileName::GetTempDir());
                    previewFile.SetFullName(wxString::Format(ui::toWxString("videam-preview-%lu.mkv"), wxGetProcessId()));
                    return ui::toStdString(previewFile.GetFullPath());
                }
            };
            CompositionState compositionState_;
            std::thread compositionThread_;

            struct SourceControls {
                wxStaticBox* groupLabel = nullptr;
                wxTreeCtrl* tree = nullptr;
            };
            SourceControls sourceControls_;

            struct MoveControls {
                enum class Target { None, LibraryFiles, OutputTracks };

                wxButton* upButton = nullptr;
                wxButton* downButton = nullptr;
                Target target = Target::None;
            };
            MoveControls moveControls_;

            struct OutputControls {
                struct TableControls {
                    ui::OutputTable* table = nullptr;
                    wxButton* expandButton = nullptr;
                    wxStaticText* typeLabel = nullptr;
                    wxStaticText* defaultLabel = nullptr;
                };

                std::array<TableControls, 3> tables{};
                wxStaticBoxSizer* columnSizer = nullptr;
                int expandedTable = -1;
            };
            OutputControls outputControls_;

            ui::ProgressWidget* compositionProgress_ = nullptr;

            void BuildMenuBar();

            bool ConfirmUnsavedChanges();
            bool LoadProject(const std::string& path);
            bool SaveProject();
            bool SaveProjectAs();
            void ResetProject();
            void UpdateWindowTitle();

            void BindEvents();
            void OnClose(wxCloseEvent& event);
            void OnNewProject(wxCommandEvent& event);
            void OnOpenProject(wxCommandEvent& event);
            void OnSaveProject(wxCommandEvent& event);
            void OnSaveProjectAs(wxCommandEvent& event);
            void OnCloseProject(wxCommandEvent& event);
            void OnExit(wxCommandEvent& event);
            void OnAbout(wxCommandEvent& event);
            void OnChangeLanguage(wxCommandEvent& event);
            void OnAddMediaFiles(wxCommandEvent& event);
            void OnPreview(wxCommandEvent& event);
            void OnExport(wxCommandEvent& event);
            void OnMoveSelection(wxCommandEvent& event);
            void OnAddSelected(wxCommandEvent& event);
            void OnRemoveSelected(wxCommandEvent& event);
            void OnOutputTableExpanded(wxCommandEvent& event);
            void OnCompositionWritingStarted(wxThreadEvent& event);
            void OnCompositionOperationCompleted(wxThreadEvent& event);
            void OnSourceTreeSelectionChanged(wxTreeEvent& event);
            void OnSourceTreeContextMenu(wxTreeEvent& event);
            void OnOutputTablesSelected(wxListEvent& event);
            void OnOutputTablesDeselected(wxListEvent& event);
            void OnOutputTablesContextMenu(wxListEvent& event);
            void OnActivateTrack(wxListEvent& event);

            bool CanCompose() const;
            bool ValidateForCompose();
            bool ClosePreview();
            bool CanProceedUnlessComposing();
            bool PrepareForClose();
            bool OpenWithDefaultApplication(const wxString& path, const wxString& itemType);

            void MoveSelectedSourceFile(bool moveUp);
            void MoveSelectedTrack(bool moveUp);
            void AddSelectedStreams();
            void RemoveSelectedTracks();
            void StartCompositionOperation(const std::string& outputPath, CompositionOperationType type);
            void FinishCompositionOperation(bool succeeded, const wxString& error);
            void FinishPreview(bool succeeded, const wxString& error);
            void FinishExport(bool succeeded, const wxString& error);

            wxTreeCtrl* CreateSourceTree(wxWindow* parent);
            ui::OutputTable* CreateOutputTable(wxWindow* parent, std::size_t typeIndex);
            void RefreshSourceTree();
            void RefreshOutputTables();
            void UpdateMoveButtons();
            void ExpandOutputTable(std::size_t selectedTableIndex);
            std::vector<const media::MediaStream*> SelectedSourceStreams() const;
            std::vector<std::string> SelectedSourceFiles() const;
            void SelectSourceFile(const std::string& path, bool deselectOthers);
            void SelectSourceStream(const std::string& path, long streamIndex, bool deselectOthers);
            std::vector<std::pair<media::MediaType, std::size_t>> SelectedOutputTracks() const;
            void SelectOutputTrack(media::MediaType type, std::size_t index);
            void DeselectSourceStreamMetadata(const wxTreeItemId& selectedItem);
            void DeselectOtherOutputSelections(ui::OutputTable* selectedTable);
            const ui::SourceTreeItemData* PrepareSourceContextMenu(const wxTreeItemId& item);
            const ui::OutputTableItemData* PrepareOutputContextMenu(ui::OutputTable* table, long row);
            void PrepareOutputTrackEditCell(ui::OutputTable* table, long row);
            void StartCompositionProgress(CompositionOperationType type);
            void ShowCompositionWritingStarted();
            void FinishCompositionProgress();
    };

}
