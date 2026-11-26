// export.h - save one session as structured JSON (everything, for other
// tools) or Markdown (for reading and printing).

#ifndef COACH_COACH_EXPORT_H
#define COACH_COACH_EXPORT_H

#include <string>

#include "coach/session.h"

namespace coach::coach {

std::string ExportJson(const SessionView& s);
std::string ExportMarkdown(const SessionView& s);

// Writes the export into the exports folder and returns its path; on failure returns "" and sets *error.
// Folder: $COACH_EXPORT_DIR, else ~/Documents/Communication Coach, else <data_dir>/exports.
std::string WriteExport(const SessionView& s, bool markdown, const std::string& data_dir, std::string* error);
std::string ExportFolder(const std::string& data_dir);

}  // namespace coach::coach

#endif  // COACH_COACH_EXPORT_H
