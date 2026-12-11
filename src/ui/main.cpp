#include "ui/main.h"

#include "build_info.h"
#include "ui/languages.h"

#include <cstddef>
#include <utility>

#include <wx/button.h>
#include <wx/filefn.h>
#include <wx/icon.h>
#include <wx/intl.h>
#include <wx/menu.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/translation.h>

namespace videam::ui {

    void MainFrame::BuildMenuBar()
    {
        auto* menuBar = new wxMenuBar();

        auto* fileMenu = new wxMenu();
        menuBar->Append(fileMenu, _("File"));
        fileMenu->Append(wxID_NEW, _("New project\tCtrl+N"));
        fileMenu->Append(wxID_OPEN, _("Open project\tCtrl+O"));
        fileMenu->Append(wxID_SAVE, _("Save project\tCtrl+S"));
        fileMenu->Append(wxID_SAVEAS, _("Save project as...\tCtrl+Shift+S"));
        fileMenu->Append(wxID_CLOSE, _("Close project\tCtrl+W"));
        fileMenu->AppendSeparator();
        fileMenu->Append(ui::ids::addMediaFiles, _("Add media files\tCtrl+I"));
        fileMenu->Append(ui::ids::exportComposition, _("Compose and export\tCtrl+E"));
        fileMenu->AppendSeparator();
        fileMenu->Append(wxID_EXIT, _("Exit"));

        auto* settingsMenu = new wxMenu();
        menuBar->Append(settingsMenu, _("Settings"));
        auto* languageMenu = new wxMenu();
        settingsMenu->AppendSubMenu(languageMenu, _("Language"));
        for (std::size_t i = 0; i < ui::languageOptions.size(); ++i)
            languageMenu->AppendRadioItem(ui::ids::languageBase + i, ui::toWxString(ui::languageOptions[i].label));
        const wxString activeLanguage = wxTranslations::Get()->GetBestTranslation("videam", wxLANGUAGE_ENGLISH_US);
        if (const auto languageIndex = ui::findLanguageOptionIndex(activeLanguage))
            languageMenu->Check(ui::ids::languageBase + *languageIndex, true);

        auto* helpMenu = new wxMenu();
        menuBar->Append(helpMenu, _("Help"));
        helpMenu->Append(wxID_ABOUT, WxFormat(_("About %s"), VIDEAM_NAME));

        SetMenuBar(menuBar);
    }

    MainFrame::MainFrame(std::unique_ptr<wxConfig> config) :
        wxFrame(nullptr, wxID_ANY, ui::toWxString(VIDEAM_NAME), wxDefaultPosition, wxSize(1080, 720)),
        config_(std::move(config))
    {
        SetMinSize(wxSize(720, 675));
    #ifdef __WXMSW__
        SetIcon(wxIcon("IDI_ICON1", wxBITMAP_TYPE_ICO_RESOURCE));
    #endif

        BuildMenuBar();

        auto* panel = new wxPanel(this);
        auto* root = new wxBoxSizer(wxVERTICAL);
        panel->SetSizer(root);

        // Toolbar
        auto* toolbar = new wxGridSizer(1, 3, 0, 0);
        root->Add(toolbar, 0, wxEXPAND | wxTOP | wxLEFT | wxRIGHT, FromDIP(10));

        // : Open media button
        auto* openButton = new wxButton(panel, ui::ids::addMediaFiles, _("Add media files"));
        toolbar->Add(openButton, 0, wxALIGN_LEFT);

        // : Composition progress
        compositionProgress_ = new ui::ProgressWidget(panel, ui::ids::compositionProgress);
        toolbar->Add(compositionProgress_, 0, wxALIGN_CENTER);

        // : Preview and compose buttons
        auto* actionButtons = new wxBoxSizer(wxHORIZONTAL);
        toolbar->Add(actionButtons, 0, wxALIGN_RIGHT);
        auto* previewButton = new wxButton(panel, ui::ids::previewComposition, _("Preview"));
        actionButtons->Add(previewButton, 0, wxRIGHT, FromDIP(5));
        previewButton->SetToolTip(_("Create a temporary preview of the composition"));
        auto* composeButton = new wxButton(panel, ui::ids::exportComposition, _("Compose and export"));
        actionButtons->Add(composeButton, 0, wxLEFT, FromDIP(5));
        composeButton->SetDefault();

        // Composition area
        auto* compositionArea = new wxBoxSizer(wxHORIZONTAL);
        root->Add(compositionArea, 1, wxEXPAND | wxALL, FromDIP(10));

        // : Source column
        auto* sourceColumn = new wxStaticBoxSizer(wxVERTICAL, panel, _("Available media files and streams"));
        compositionArea->Add(sourceColumn, 1, wxEXPAND | wxRIGHT, FromDIP(5));
        sourceControls_.groupLabel = sourceColumn->GetStaticBox();
        sourceControls_.tree = CreateSourceTree(panel);
        sourceColumn->Add(sourceControls_.tree, 1, wxEXPAND | wxALL, FromDIP(5));

        // : Control buttons column
        auto* controlColumn = new wxBoxSizer(wxVERTICAL);
        compositionArea->Add(controlColumn, 0, wxEXPAND | wxALIGN_CENTER_VERTICAL, FromDIP(5));
        controlColumn->AddStretchSpacer(1);
        moveControls_.upButton = new wxButton(panel, ui::ids::moveSelectionUp, ui::toWxString("↑"));
        controlColumn->Add(moveControls_.upButton, 0, wxEXPAND | wxBOTTOM, FromDIP(2));
        moveControls_.upButton->SetToolTip(_("Move the selected item up"));
        moveControls_.upButton->Disable();
        moveControls_.downButton = new wxButton(panel, ui::ids::moveSelectionDown, ui::toWxString("↓"));
        controlColumn->Add(moveControls_.downButton, 0, wxEXPAND | wxTOP, FromDIP(2));
        moveControls_.downButton->SetToolTip(_("Move the selected item down"));
        moveControls_.downButton->Disable();
        controlColumn->AddSpacer(FromDIP(20));
        auto* addButton = new wxButton(panel, ui::ids::addSelectedStreams, _("Add") + ui::toWxString(" →"));
        controlColumn->Add(addButton, 0, wxEXPAND | wxBOTTOM, FromDIP(2));
        addButton->SetToolTip(_("Add the selected files or streams"));
        auto* removeButton = new wxButton(panel, ui::ids::removeSelectedTracks, ui::toWxString("← ") + _("Remove"));
        controlColumn->Add(removeButton, 0, wxEXPAND | wxTOP, FromDIP(2));
        removeButton->SetToolTip(_("Remove the selected streams from the composition"));
        controlColumn->AddStretchSpacer(1);

        // : Output column
        outputControls_.columnSizer = new wxStaticBoxSizer(wxVERTICAL, panel, _("Final composition"));
        compositionArea->Add(outputControls_.columnSizer, 1, wxEXPAND | wxLEFT, FromDIP(5));
        for (std::size_t i = 0; i < outputControls_.tables.size(); ++i) {
            auto& output = outputControls_.tables[i];
            auto* outputGroup = new wxBoxSizer(wxVERTICAL);
            outputControls_.columnSizer->Add(outputGroup, 1, wxEXPAND | wxALL, FromDIP(5));
            auto* groupHeader = new wxBoxSizer(wxHORIZONTAL);
            outputGroup->Add(groupHeader, 0, wxEXPAND);
            output.expandButton = new wxButton(panel, ui::ids::outputTableExpandedBase + i, ui::toWxString("▴"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
            groupHeader->Add(output.expandButton, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(5));
            output.expandButton->SetToolTip(_("Show only this section"));
            output.typeLabel = new wxStaticText(panel, wxID_ANY, ui::mediaTypeLabel(media::mediaTypeFor(i)));
            groupHeader->Add(output.typeLabel, 0, wxALIGN_CENTER_VERTICAL);
            groupHeader->AddStretchSpacer(1);
            output.defaultLabel = new wxStaticText(panel, wxID_ANY, wxEmptyString);
            groupHeader->Add(output.defaultLabel, 0, wxALIGN_CENTER_VERTICAL);
            output.table = CreateOutputTable(panel, i);
            outputGroup->Add(output.table, 1, wxEXPAND);
        }

        BindEvents();

        UpdateWindowTitle();
        RefreshSourceTree();
        RefreshOutputTables();
    }

    MainFrame::~MainFrame()
    {
        if (compositionThread_.joinable())
            compositionThread_.join();
        const wxString previewPath = ui::toWxString(CompositionState::PreviewOutputPath());
        if (wxFileExists(previewPath))
            wxRemoveFile(previewPath);
    }

}
