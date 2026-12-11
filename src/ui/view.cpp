#include "ui/main.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <wx/button.h>
#include <wx/dnd.h>
#include <wx/filename.h>
#include <wx/font.h>
#include <wx/intl.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/treectrl.h>

namespace videam::ui {
    namespace {

        class MediaFilesDropTarget final : public wxFileDropTarget {
            public:
                explicit MediaFilesDropTarget(MainFrame& frame) : frame_(frame) {}

                bool OnDropFiles(wxCoord, wxCoord, const wxArrayString& paths) override
                {
                    bool addedAny = false;
                    for (const auto& path : paths)
                        addedAny = frame_.AddMediaFile(ui::toStdString(path)) || addedAny;
                    return addedAny;
                }

            private:
                MainFrame& frame_;
        };

    }

    wxTreeCtrl* MainFrame::CreateSourceTree(wxWindow* parent)
    {
        auto* tree = new wxTreeCtrl(
            parent, ui::ids::sourceTableBase,
            wxDefaultPosition, wxDefaultSize,
            wxTR_HAS_BUTTONS | wxTR_LINES_AT_ROOT | wxTR_MULTIPLE | wxTR_HIDE_ROOT | wxBORDER_SUNKEN
        );

        tree->SetDropTarget(new MediaFilesDropTarget(*this));

        tree->Bind(wxEVT_TREE_SEL_CHANGED, &MainFrame::OnSourceTreeSelectionChanged, this);
        tree->Bind(wxEVT_TREE_ITEM_RIGHT_CLICK, &MainFrame::OnSourceTreeContextMenu, this);

        return tree;
    }

    ui::OutputTable* MainFrame::CreateOutputTable(wxWindow* parent, std::size_t tableIndex)
    {
        auto* table = new ui::OutputTable(
            parent, ui::ids::outputTableBase + static_cast<int>(tableIndex),
            wxLC_REPORT | wxLC_NO_HEADER | wxLC_HRULES | wxLC_VRULES | wxBORDER_SUNKEN
        );
        table->Bind(wxEVT_LIST_ITEM_SELECTED, &MainFrame::OnOutputTablesSelected, this);
        table->Bind(wxEVT_LIST_ITEM_DESELECTED, &MainFrame::OnOutputTablesDeselected, this);
        table->Bind(wxEVT_LIST_ITEM_RIGHT_CLICK, &MainFrame::OnOutputTablesContextMenu, this);
        table->Bind(wxEVT_LIST_ITEM_ACTIVATED, &MainFrame::OnActivateTrack, this);

        return table;
    }

    void MainFrame::RefreshSourceTree()
    {
        const auto mediaFiles = mediaLibrary_.files();

        std::size_t streamCount = 0;
        for (const auto& stream : mediaLibrary_.streams())
            if (stream.type != media::MediaType::Other)
                ++streamCount;

        const wxString filesText = WxFormat(
            wxPLURAL("%zu media file", "%zu media files", mediaFiles.size()),
            mediaFiles.size()
        );
        const wxString streamsText = WxFormat(
            wxPLURAL("%zu available stream", "%zu available streams", streamCount),
            streamCount
        );
        sourceControls_.groupLabel->SetLabel(WxFormat(_("%s, %s"), filesText, streamsText));

        sourceControls_.tree->DeleteAllItems();

        const wxTreeItemId rootItem = sourceControls_.tree->AddRoot(wxEmptyString);
        if (!rootItem.IsOk())
            return;

        for (const auto& path : mediaFiles) {
            const wxTreeItemId fileItem = sourceControls_.tree->AppendItem(
                rootItem,
                wxFileName(ui::toWxString(path)).GetFullName(),
                -1, -1,
                new ui::SourceTreeItemData(ui::SourceItemDataType::MediaFile, path)
            );
            if (!fileItem.IsOk())
                continue;

            wxFont fileFont = sourceControls_.tree->GetFont();
            fileFont.SetWeight(wxFONTWEIGHT_BOLD);
            fileFont.SetStyle(wxFONTSTYLE_ITALIC);
            sourceControls_.tree->SetItemFont(fileItem, fileFont);

            for (const auto* stream : mediaLibrary_.streamsFor(path)) {
                const wxTreeItemId streamItem = sourceControls_.tree->AppendItem(
                    fileItem,
                    WxFormat(_("Stream %d %s"), stream->index, ui::toWxString(" · ") + ui::mediaTypeLabel(stream->type)),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::Stream, stream->index)
                );
                if (!streamItem.IsOk())
                    continue;

                wxFont streamFont = sourceControls_.tree->GetFont();
                streamFont.SetWeight(wxFONTWEIGHT_BOLD);
                sourceControls_.tree->SetItemFont(streamItem, streamFont);

                sourceControls_.tree->AppendItem(
                    streamItem,
                    WxFormat(_("Codec: %s"), stream->codec),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::StreamMetadata)
                );
                sourceControls_.tree->AppendItem(
                    streamItem,
                    WxFormat(_("Details: %s"), stream->details),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::StreamMetadata)
                );
                sourceControls_.tree->AppendItem(
                    streamItem,
                    WxFormat(_("Default: %s"), stream->isDefault ? _("Yes") : _("No")),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::StreamMetadata)
                );
                sourceControls_.tree->AppendItem(
                    streamItem,
                    WxFormat(_("Language: %s"), stream->language),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::StreamMetadata)
                );
                sourceControls_.tree->AppendItem(
                    streamItem,
                    WxFormat(_("Title: %s"), stream->title),
                    -1, -1,
                    new ui::SourceTreeItemData(ui::SourceItemDataType::StreamMetadata)
                );
            }
            sourceControls_.tree->Expand(fileItem);
        }

        UpdateMoveButtons();
    }

    void MainFrame::RefreshOutputTables()
    {
        for (std::size_t tableIndex = 0; tableIndex < outputControls_.tables.size(); ++tableIndex) {
            auto& output = outputControls_.tables[tableIndex];
            auto* table = output.table;
            if (!table->ClearRows())
                return;

            const auto mediaType = media::mediaTypeFor(tableIndex);
            const auto& tracksInType = composition_.tracksFor(mediaType);

            std::size_t defaultIndex = tracksInType.size();
            for (std::size_t index = 0; index < tracksInType.size(); ++index) {
                if (tracksInType[index].isDefault) {
                    defaultIndex = index;
                    break;
                }
            }

            output.typeLabel->SetLabel(
                ui::mediaTypeLabel(mediaType)
                    + WxFormat(_(" (%zu)"), tracksInType.size())
            );
            outputControls_.tables[0].table->GetParent()->Layout();

            output.defaultLabel->SetLabel(
                defaultIndex < tracksInType.size()
                    ? WxFormat(_("Stream %zu default"), composition_.trackIndex(mediaType, defaultIndex))
                    : _("No default")
            );
            outputControls_.tables[0].table->GetParent()->Layout();

            for (std::size_t index = 0; index < tracksInType.size(); ++index) {
                const auto& track = tracksInType[index];

                table->AppendRow(
                    WxFormat(_("Stream %zu"), composition_.trackIndex(mediaType, index)),
                    WxFormat(_("(Stream %d) "), track.stream.index) + wxFileName(ui::toWxString(track.stream.file)).GetFullName(),
                    ui::OutputTableItemData{std::nullopt, index}
                );

                table->AppendRow(
                    _("Codec"),
                    ui::toWxString(track.stream.codec),
                    ui::OutputTableItemData{ui::OutputTableItemDataMetadata::Codec, index},
                    true
                );
                table->AppendRow(
                    _("Details"),
                    ui::toWxString(track.stream.details),
                    ui::OutputTableItemData{ui::OutputTableItemDataMetadata::Details, index},
                    true
                );
                table->AppendRow(
                    _("Default"),
                    track.isDefault ? _("Yes") : _("No"),
                    ui::OutputTableItemData{ui::OutputTableItemDataMetadata::Default, index},
                    true
                );
                table->AppendRow(
                    _("Language"),
                    ui::toWxString(track.stream.language),
                    ui::OutputTableItemData{ui::OutputTableItemDataMetadata::Language, index},
                    true
                );
                table->AppendRow(
                    _("Title"),
                    ui::toWxString(track.stream.title),
                    ui::OutputTableItemData{ui::OutputTableItemDataMetadata::Title, index},
                    true
                );
            }

            table->SetColumnWidth(0, wxLIST_AUTOSIZE);
            table->FitLastColumn();
        }

        UpdateMoveButtons();
    }

    void MainFrame::UpdateMoveButtons()
    {
        bool canMoveUp = false;
        bool canMoveDown = false;

        if (moveControls_.target == MoveControls::Target::LibraryFiles) {
            const auto selectedSourceFiles = SelectedSourceFiles();
            if (selectedSourceFiles.size() == 1) {
                const auto files = mediaLibrary_.files();
                const auto file = std::find(files.begin(), files.end(), selectedSourceFiles.front());
                if (file != files.end()) {
                    const auto index = static_cast<std::size_t>(file - files.begin());
                    canMoveUp = index > 0;
                    canMoveDown = index + 1 < files.size();
                }
            }
        }
        else if (moveControls_.target == MoveControls::Target::OutputTracks) {
            const auto selectedTracks = SelectedOutputTracks();
            if (selectedTracks.size() == 1) {
                const auto [mediaType, index] = selectedTracks.front();
                canMoveUp = index > 0;
                canMoveDown = index + 1 < composition_.tracksFor(mediaType).size();
            }
        }

        moveControls_.upButton->Enable(canMoveUp);
        moveControls_.downButton->Enable(canMoveDown);
    }

    void MainFrame::ExpandOutputTable(std::size_t selectedTableIndex)
    {
        outputControls_.expandedTable = outputControls_.expandedTable == static_cast<int>(selectedTableIndex) ? -1 : selectedTableIndex;

        for (std::size_t tableIndex = 0; tableIndex < outputControls_.tables.size(); ++tableIndex) {
            const bool expanded = outputControls_.expandedTable < 0 || tableIndex == static_cast<std::size_t>(outputControls_.expandedTable);

            auto* groupItem = outputControls_.columnSizer->GetItem(tableIndex);
            groupItem->GetSizer()->Show(outputControls_.tables[tableIndex].table, expanded);
            groupItem->SetProportion(expanded ? 1 : 0);
            outputControls_.tables[tableIndex].expandButton->SetLabel(ui::toWxString(expanded ? "▴" : "▾"));
            outputControls_.tables[tableIndex].expandButton->SetToolTip(
                outputControls_.expandedTable < 0
                    ? _("Show only this section")
                    : expanded ? _("Show all sections") : _("Expand this section")
            );
        }

        outputControls_.tables[0].table->GetParent()->Layout();
    }

    std::vector<const media::MediaStream*> MainFrame::SelectedSourceStreams() const
    {
        std::vector<const media::MediaStream*> selectedStreams;
        wxArrayTreeItemIds selectedItems;
        sourceControls_.tree->GetSelections(selectedItems);
        for (const wxTreeItemId item : selectedItems) {
            if (const auto* itemData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(item))) {
                if (itemData->type == ui::SourceItemDataType::MediaFile) {
                    const auto streamsInMediaFile = mediaLibrary_.streamsFor(itemData->mediaFile);
                    selectedStreams.insert(selectedStreams.end(), streamsInMediaFile.begin(), streamsInMediaFile.end());
                }
                else if (itemData->type == ui::SourceItemDataType::Stream) {
                    const wxTreeItemId fileItem = sourceControls_.tree->GetItemParent(item);
                    const auto* fileData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(fileItem));
                    for (const auto* stream : mediaLibrary_.streamsFor(fileData->mediaFile))
                        if (stream->index == itemData->streamIndex) {
                            selectedStreams.push_back(stream);
                            break;
                        }
                }
            }
        }

        return selectedStreams;
    }

    std::vector<std::string> MainFrame::SelectedSourceFiles() const
    {
        std::vector<std::string> selectedSourceFiles;

        wxArrayTreeItemIds selectedItems;
        sourceControls_.tree->GetSelections(selectedItems);
        for (const wxTreeItemId item : selectedItems) {
            const auto* itemData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(item));
            if (itemData && itemData->type == ui::SourceItemDataType::MediaFile)
                selectedSourceFiles.push_back(itemData->mediaFile);
        }

        return selectedSourceFiles;
    }

    void MainFrame::SelectSourceFile(const std::string& path, bool deselectOthers)
    {
        const wxTreeItemId rootItem = sourceControls_.tree->GetRootItem();
        wxTreeItemIdValue cookie;
        for (wxTreeItemId item = sourceControls_.tree->GetFirstChild(rootItem, cookie);
            item.IsOk(); item = sourceControls_.tree->GetNextChild(rootItem, cookie)) {
            const auto* itemData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(item));
            if (itemData && itemData->type == ui::SourceItemDataType::MediaFile && itemData->mediaFile == path) {
                if (deselectOthers)
                    sourceControls_.tree->UnselectAll();
                sourceControls_.tree->SelectItem(item);
                sourceControls_.tree->EnsureVisible(item);
                return;
            }
        }
    }

    void MainFrame::SelectSourceStream(const std::string& path, long streamIndex, bool deselectOthers)
    {
        const wxTreeItemId rootItem = sourceControls_.tree->GetRootItem();
        wxTreeItemIdValue fileCookie;
        for (wxTreeItemId fileItem = sourceControls_.tree->GetFirstChild(rootItem, fileCookie);
            fileItem.IsOk(); fileItem = sourceControls_.tree->GetNextChild(rootItem, fileCookie)) {
            const auto* fileData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(fileItem));
            if (!fileData || fileData->type != ui::SourceItemDataType::MediaFile || fileData->mediaFile != path)
                continue;

            wxTreeItemIdValue streamCookie;
            for (wxTreeItemId streamItem = sourceControls_.tree->GetFirstChild(fileItem, streamCookie);
                streamItem.IsOk(); streamItem = sourceControls_.tree->GetNextChild(fileItem, streamCookie)) {
                const auto* streamData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(streamItem));
                if (streamData && streamData->type == ui::SourceItemDataType::Stream && streamData->streamIndex == streamIndex) {
                    sourceControls_.tree->Expand(fileItem);
                    if (deselectOthers)
                        sourceControls_.tree->UnselectAll();
                    sourceControls_.tree->SelectItem(streamItem);
                    sourceControls_.tree->EnsureVisible(streamItem);
                    return;
                }
            }
            return;
        }
    }

    std::vector<std::pair<media::MediaType, std::size_t>> MainFrame::SelectedOutputTracks() const
    {
        std::vector<std::pair<media::MediaType, std::size_t>> selectedTracks;

        for (std::size_t tableIndex = 0; tableIndex < outputControls_.tables.size(); ++tableIndex) {
            auto* table = outputControls_.tables[tableIndex].table;
            long row = -1;
            while ((row = table->GetNextItem(row, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED)) != -1) {
                const auto* rowData = table->GetRowData(row);
                if (rowData && !rowData->metadataType)
                    selectedTracks.emplace_back(media::mediaTypeFor(tableIndex), rowData->index);
            }
        }

        return selectedTracks;
    }

    void MainFrame::SelectOutputTrack(media::MediaType type, std::size_t index)
    {
        auto* table = outputControls_.tables[static_cast<std::size_t>(type)].table;
        for (long row = 0; row < table->GetItemCount(); ++row) {
            const auto* rowData = table->GetRowData(row);
            if (rowData && !rowData->metadataType && rowData->index == index) {
                table->SetItemState(row, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
                table->EnsureVisible(row);
                return;
            }
        }
    }

    void MainFrame::DeselectSourceStreamMetadata(const wxTreeItemId& selectedItem)
    {
        if (!selectedItem.IsOk())
            return;

        const auto* itemData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(selectedItem));
        if (itemData && itemData->type == ui::SourceItemDataType::StreamMetadata && sourceControls_.tree->IsSelected(selectedItem))
            sourceControls_.tree->UnselectItem(selectedItem);
    }

    void MainFrame::DeselectOtherOutputSelections(ui::OutputTable* selectedTable)
    {
        for (const auto& output : outputControls_.tables)
            if (output.table != selectedTable) {
                auto* table = output.table;
                long row = -1;
                while ((row = table->GetNextItem(row, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED)) != -1)
                    table->SetItemState(row, 0, wxLIST_STATE_SELECTED);
            }
    }

    const ui::SourceTreeItemData* MainFrame::PrepareSourceContextMenu(const wxTreeItemId& item)
    {
        if (!item.IsOk())
            return nullptr;

        const auto* itemData = dynamic_cast<ui::SourceTreeItemData*>(sourceControls_.tree->GetItemData(item));
        if (itemData && itemData->type != ui::SourceItemDataType::StreamMetadata && !sourceControls_.tree->IsSelected(item)) {
            sourceControls_.tree->UnselectAll();
            sourceControls_.tree->SelectItem(item);
        }

        return itemData;
    }

    const ui::OutputTableItemData* MainFrame::PrepareOutputContextMenu(ui::OutputTable* table, long row)
    {
        if (row < 0)
            return nullptr;

        const auto* rowData = table->GetRowData(row);
        if (!rowData || rowData->metadataType)
            return nullptr;

        return rowData;
    }

    void MainFrame::PrepareOutputTrackEditCell(ui::OutputTable* table, long row)
    {
        const auto* rowData = table->GetRowData(row);
        if (!rowData)
            return;

        const auto rowContext = *rowData;
        if (!rowContext.metadataType.has_value())
            return;

        const auto metadataType = rowContext.metadataType.value();
        if (metadataType != ui::OutputTableItemDataMetadata::Language && metadataType != ui::OutputTableItemDataMetadata::Title)
            return;

        const auto mediaType = media::mediaTypeFor(static_cast<std::size_t>(table->GetId() - ui::ids::outputTableBase));
        table->EditCell(row, 1,
            [this, mediaType, rowContext, metadataType](const wxString& editedValue) {
                const std::string value = ui::toStdString(editedValue);

                bool changed;
                switch (metadataType) {
                    case ui::OutputTableItemDataMetadata::Language:
                        changed = composition_.setLanguage(mediaType, rowContext.index, value);
                        break;
                    case ui::OutputTableItemDataMetadata::Title:
                        changed = composition_.setTitle(mediaType, rowContext.index, value);
                        break;
                    default:
                        return false;
                }
                if (changed) {
                    document_.isDirty = true;
                    UpdateWindowTitle();
                }

                return changed;
            }
        );
    }

    void MainFrame::StartCompositionProgress(CompositionOperationType type)
    {
        if (auto* composeButton = dynamic_cast<wxButton*>(FindWindowById(ui::ids::exportComposition)))
            composeButton->Disable();
        if (auto* previewButton = dynamic_cast<wxButton*>(FindWindowById(ui::ids::previewComposition)))
            previewButton->Disable();
        GetMenuBar()->Enable(wxID_CLOSE, false);
        GetMenuBar()->Enable(ui::ids::exportComposition, false);

        compositionProgress_->Start(
            type == CompositionOperationType::Preview ? _("Composing preview...") : _("Composing..."));
        compositionProgress_->GetParent()->Layout();
    }

    void MainFrame::ShowCompositionWritingStarted()
    {
        compositionProgress_->SetStatus(
            compositionState_.type == CompositionOperationType::Preview ?
                _("Generating preview...") : _("Exporting...")
        );
    }

    void MainFrame::FinishCompositionProgress()
    {
        if (auto* previewButton = dynamic_cast<wxButton*>(FindWindowById(ui::ids::previewComposition)))
            previewButton->Enable(CanCompose());
        if (auto* composeButton = dynamic_cast<wxButton*>(FindWindowById(ui::ids::exportComposition)))
            composeButton->Enable(CanCompose());

        GetMenuBar()->Enable(wxID_CLOSE, true);
        GetMenuBar()->Enable(ui::ids::exportComposition, true);

        compositionProgress_->Stop();
        compositionProgress_->GetParent()->Layout();
    }



}
