#include "ui/main.h"

#include "build_info.h"

#include <string>
#include <utility>

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/msgdlg.h>

namespace videam::ui {

    bool MainFrame::ConfirmUnsavedChanges()
    {
        if (!document_.isDirty)
            return true;

        const int answer = wxMessageBox(
            _("Do you want to save the project changes?"),
            _("Unsaved changes"),
            wxYES_NO | wxCANCEL | wxICON_QUESTION,
            this
        );

        if (answer == wxYES)
            return SaveProject();
        return answer == wxNO;
    }

    bool MainFrame::LoadProject(const std::string& path)
    {
        wxString error;

        ProjectDocument loadedProject;
        media::MediaLibrary loadedLibrary;
        media::Composition loadedComposition;

        if (!loadedProject.load(path, loadedLibrary, loadedComposition, error))
        {
            wxMessageBox(
                error,
                _("Could not open"),
                wxOK | wxICON_ERROR,
                this
            );
            return false;
        }

        mediaLibrary_ = std::move(loadedLibrary);
        composition_ = std::move(loadedComposition);
        document_ = std::move(loadedProject);
        return true;
    }

    bool MainFrame::SaveProject()
    {
        if (document_.path.empty())
            return SaveProjectAs();

        wxString error;
        if (!document_.save(mediaLibrary_, composition_, error)) {
            wxMessageBox(
                error,
                _("Could not save project"),
                wxOK | wxICON_ERROR,
                this
            );
            return false;
        }

        UpdateWindowTitle();
        return true;
    }

    bool MainFrame::SaveProjectAs()
    {
        wxFileDialog dialog(
            this,
            _("Save Videam project"),
            wxEmptyString,
            wxEmptyString,
            _("Videam projects (*.vproj)|*.vproj"),
            wxFD_SAVE | wxFD_OVERWRITE_PROMPT
        );
        if (dialog.ShowModal() != wxID_OK)
            return false;

        const std::string previousProjectPath = document_.path;
        document_.path = ui::toStdString(dialog.GetPath());
        if (SaveProject())
            return true;

        document_.path = previousProjectPath;
        return false;
    }

    void MainFrame::ResetProject()
    {
        mediaLibrary_.clear();
        composition_.clear();
        document_.clear();

        UpdateWindowTitle();
        RefreshSourceTree();
        RefreshOutputTables();
    }

    void MainFrame::UpdateWindowTitle()
    {
        wxString title = ui::toWxString(VIDEAM_NAME);
        if (!document_.path.empty())
            title += " - " + wxFileName(ui::toWxString(document_.path)).GetFullName();
        if (document_.isDirty)
            title += " *";
        SetTitle(title);
    }

}
