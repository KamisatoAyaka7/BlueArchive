#ifndef DATABASE_H
#define DATABASE_H

#include <vector>

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

#include "student.h"

// Owns the class data stored in <class>/basic.json and
// <class>/students_data/<id>.json. Every mutating operation validates its
// input first, so a failed operation never leaves the data half-changed.
class Database
{
public:
    explicit Database(const QString &setPath = QString());

    // Loads from disk. On failure the current in-memory data is untouched and
    // `error` describes the problem. Legacy quirks that the original app could
    // create (blank/duplicate exam or subject names, out-of-range numbers,
    // student grids larger than basic.json) are repaired without dropping
    // recorded data; `warnings` receives a description of each repair.
    bool readAll(QString *error = nullptr, QStringList *warnings = nullptr);
    // Writes all data atomically per file and removes files of students that
    // were deleted in this session. Unknown JSON files are never touched.
    bool writeAll(QString *error = nullptr);

    // True when there are in-memory changes not yet written to disk.
    bool isDirty() const { return m_dirty; }

    const QString &path() const { return m_path; }
    const std::vector<Student> &students() const { return m_students; }
    const QStringList &subjects() const { return m_subjects; }
    const QStringList &exams() const { return m_exams; }

    const Subject *cell(int studentIndex, int examIndex, int subjectIndex) const;
    bool setCell(int studentIndex, int examIndex, int subjectIndex, const Subject &subject);
    int indexOfStudent(const QString &id) const;

    // scoresByExam[exam][subject]
    bool addStudent(const QString &name, const QString &id,
                    const SubjectMatrix &scoresByExam, QString *error = nullptr);
    // scoresByStudent[student][subject]
    bool addExam(const QString &name, const SubjectMatrix &scoresByStudent,
                 QString *error = nullptr);
    // scoresByExamStudent[exam][student]
    bool addSubject(const QString &name, const SubjectMatrix &scoresByExamStudent,
                    QString *error = nullptr);

    bool deleteStudent(const QString &id);
    bool deleteExam(const QString &name);
    bool deleteSubject(const QString &name);

    static bool isValidStudentId(const QString &id);

private:
    std::vector<Student> m_students;
    QStringList m_subjects;
    QStringList m_exams;
    QString m_path;
    // Content hashes of student JSON files that belong to the loaded class
    // (or were written by this instance), keyed by file name. Only unchanged
    // files owned here may be removed when a student is deleted; unknown or
    // externally changed files are preserved.
    QHash<QString, QByteArray> m_ownedStudentFiles;
    bool m_dirty = false;
};

#endif // DATABASE_H
