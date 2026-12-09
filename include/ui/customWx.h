#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <wx/event.h>
#include <wx/font.h>
#include <wx/gauge.h>
#include <wx/gdicmn.h>
#include <wx/listctrl.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/string.h>
#include <wx/textctrl.h>
#include <wx/timer.h>

namespace videam::ui {

    /** Converts UTF-8 text to wxWidgets' string type. */
    inline wxString toWxString(const std::string& value)
    {
        return wxString::FromUTF8(value.c_str());
    }

    /** Converts a UTF-8 string literal to wxWidgets' string type. */
    inline wxString toWxString(const char* value)
    {
        return wxString::FromUTF8(value);
    }

    /** Converts a wxWidgets string to a UTF-8 std::string. */
    inline std::string toStdString(const wxString& value)
    {
        return value.ToStdString(wxConvUTF8);
    }

    template <typename... Args>
    wxString WxFormat(const wxString& format, const Args&... args)
    {
        if constexpr (sizeof...(Args) == 0)
            return format;
        else {
            const auto convert = [](const auto& value) {
                using Value = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Value, wxString>)
                    return value;
                else if constexpr (
                    std::is_same_v<Value, std::string> ||
                    std::is_convertible_v<Value, const char*>
                )
                    return toWxString(value);
                else
                    return value;
            };
            return wxString::Format(format, convert(args)...);
        }
    }

    template <typename... Args>
    std::string StdFormat(const wxString& format, const Args&... args)
    {
        return toStdString(WxFormat(format, args...));
    }

    class ProgressWidget final : public wxPanel {
        public:
            ProgressWidget(wxWindow* parent, wxWindowID id) :
                wxPanel(parent, id),
                timer_(this)
            {
                statusLabel_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
                progressGauge_ = new wxGauge(this, wxID_ANY, 100);

                auto* layout = new wxBoxSizer(wxHORIZONTAL);
                layout->Add(statusLabel_, 0, wxRIGHT, FromDIP(5));
                layout->Add(progressGauge_, 1, wxLEFT, FromDIP(5));
                SetSizer(layout);
                Bind(wxEVT_TIMER, &ProgressWidget::OnTimer, this, timer_.GetId());
                Hide();
            }

            void Start(const wxString& status)
            {
                statusLabel_->SetLabel(status);
                progressGauge_->Pulse();
                timer_.Start(100);
                Show();
                Layout();
                GetParent()->Layout();
            }

            void Stop()
            {
                timer_.Stop();
                Hide();
                GetParent()->Layout();
            }

            void SetStatus(const wxString& status)
            {
                statusLabel_->SetLabel(status);
            }

        private:
            void OnTimer(wxTimerEvent&)
            {
                progressGauge_->Pulse();
            }

            wxStaticText* statusLabel_;
            wxGauge* progressGauge_;
            wxTimer timer_;
    };

    template <typename RowData>
    class ListTable final : public wxListCtrl {
        public:
            using CellEditHandler = std::function<bool(const wxString&)>;

            ListTable(wxWindow* parent, wxWindowID id, long style) :
                wxListCtrl(parent, id, wxDefaultPosition, wxDefaultSize, style)
            {
                AppendColumn(wxEmptyString, wxLIST_FORMAT_LEFT);
                AppendColumn(wxEmptyString, wxLIST_FORMAT_LEFT);
                Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
                    FitLastColumn();
                    event.Skip();
                });
            }

            ~ListTable() override
            {
                ClearRows();
            }

            void FitLastColumn()
            {
                SetColumnWidth(1, std::max(0, GetClientSize().GetWidth() - GetColumnWidth(0)));
            }

            long AppendRow(const wxString& label, const wxString& value, RowData data, bool isDetail = false)
            {
                const long row = InsertItem(
                    GetItemCount(),
                    isDetail ? wxString("    ") + label : label
                );
                if (row == -1)
                    return -1;

                if (!SetItem(row, 1, value)) {
                    DeleteItem(row);
                    return -1;
                }
                if (!SetRowData(row, std::move(data))) {
                    DeleteItem(row);
                    return -1;
                }
                if (!isDetail) {
                    wxFont rowFont = GetFont();
                    rowFont.SetWeight(wxFONTWEIGHT_BOLD);
                    SetItemFont(row, rowFont);
                }
                return row;
            }

            bool SetRowData(long row, RowData data)
            {
                if (row < 0 || row >= GetItemCount() || GetItemData(row) != 0)
                    return false;

                auto rowData = std::make_unique<RowData>(std::move(data));
                if (!SetItemPtrData(row, reinterpret_cast<wxUIntPtr>(rowData.get())))
                    return false;
                rowData_.push_back(std::move(rowData));
                return true;
            }

            const RowData* GetRowData(long row) const
            {
                if (row < 0 || row >= GetItemCount())
                    return nullptr;
                return reinterpret_cast<const RowData*>(GetItemData(row));
            }

            void EditCell(long row, int column, CellEditHandler onCommit)
            {
                if (row < 0 || row >= GetItemCount() || column < 0 || column >= GetColumnCount())
                    return;

                FinishCellEdit(true);
                const std::size_t request = ++cellEdit_.request;
                const wxUIntPtr rowData = GetItemData(row);
                CallAfter([this, request, row, column, rowData, onCommit = std::move(onCommit)]() mutable {
                    if (request != cellEdit_.request || GetItemData(row) != rowData)
                        return;

                    wxRect cellRect;
                    if (!GetSubItemRect(row, column, cellRect))
                        return;

                    cellEdit_.editor = new wxTextCtrl(
                        this, wxID_ANY,
                        GetItemText(row, column), cellRect.GetPosition(), cellRect.GetSize(),
                        wxTE_PROCESS_ENTER
                    );
                    auto* editor = cellEdit_.editor;
                    editor->SelectAll();
                    editor->SetFocus();
                    editor->Bind(wxEVT_TEXT_ENTER, [this] (wxCommandEvent&) {
                        FinishCellEdit(true);
                    });
                    editor->Bind(wxEVT_CHAR_HOOK, [this] (wxKeyEvent& event) {
                        if (event.GetKeyCode() == WXK_ESCAPE)
                            FinishCellEdit(false);
                        else
                            event.Skip();
                    });
                    editor->Bind(wxEVT_KILL_FOCUS, [this, editor, request] (wxFocusEvent& event) {
                        CallAfter([this, editor, request] {
                            if (cellEdit_.editor == editor && cellEdit_.request == request)
                                FinishCellEdit(true);
                        });
                        event.Skip();
                    });

                    cellEdit_.onCommit = [this, row, column, onCommit = std::move(onCommit)] (const wxString& value) {
                        if (!onCommit || !onCommit(value))
                            return false;
                        return SetItem(row, column, value);
                    };
                });
            }

            void CancelCellEdit()
            {
                ++cellEdit_.request;
                FinishCellEdit(false);
            }

            bool ClearRows()
            {
                CancelCellEdit();
                if (!DeleteAllItems())
                    return false;
                rowData_.clear();
                return true;
            }

        private:
            struct CellEditState {
                wxTextCtrl* editor = nullptr;
                CellEditHandler onCommit;
                std::size_t request = 0;
            };

            void FinishCellEdit(bool saveChanges)
            {
                if (!cellEdit_.editor)
                    return;
                auto* editor = std::exchange(cellEdit_.editor, nullptr);
                auto onCommit = std::exchange(cellEdit_.onCommit, CellEditHandler{});

                if (saveChanges && onCommit)
                    onCommit(editor->GetValue());

                editor->Destroy();
            }

            std::vector<std::unique_ptr<RowData>> rowData_;
            CellEditState cellEdit_;
    };

}
