#include "database.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>
#include <QSet>

namespace
{
void assignError(QString *error, const QString &message)
{
    if (error != nullptr)
        *error = message;
}

QString displayPath(const QString &filePath)
{
    return QDir::toNativeSeparators(filePath);
}

QByteArray fileContentHash(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha1);
}

bool readJsonObject(const QString &filePath, QJsonObject &object, QString *error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assignError(error, QStringLiteral("Could not open %1: %2")
                               .arg(displayPath(filePath), file.errorString()));
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        assignError(error, QStringLiteral("Invalid JSON in %1: %2")
                               .arg(displayPath(filePath), parseError.errorString()));
        return false;
    }
    if (!document.isObject()) {
        assignError(error, QStringLiteral("%1 must contain a JSON object")
                               .arg(displayPath(filePath)));
        return false;
    }

    object = document.object();
    return true;
}

bool writeJsonObject(const QString &filePath, const QJsonObject &object, QString *error)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        assignError(error, QStringLiteral("Could not open %1 for writing: %2")
                               .arg(displayPath(filePath), file.errorString()));
        return false;
    }
    file.write(QJsonDocument(object).toJson());
    if (!file.commit()) {
        assignError(error, QStringLiteral("Could not write %1: %2")
                               .arg(displayPath(filePath), file.errorString()));
        return false;
    }
    return true;
}

bool readNumber(const QJsonArray &values, int index, double &out)
{
    const QJsonValue value = values.at(index);
    if (!value.isDouble())
        return false;
    out = value.toDouble();
    return std::isfinite(out);
}

QString uniqueName(const QString &candidate, const QStringList &existing,
                   const QString &fallback)
{
    QString base = candidate.trimmed();
    if (base.isEmpty())
        base = fallback;
    QString unique = base;
    int suffix = 2;
    while (existing.contains(unique))
        unique = base + QStringLiteral(" (%1)").arg(suffix++);
    return unique;
}

// Reads a subjects/exams list. Blank names and duplicates are repaired (the
// original add forms allowed both) so old classes remain openable. Names are
// trimmed so they can be deleted again through the UI.
bool readNameList(const QJsonValue &value, const QString &field, const QString &singular,
                  QStringList &names, QStringList &warnings, QString *error)
{
    names.clear();
    if (value.isUndefined())
        return true;
    if (!value.isArray()) {
        assignError(error, QStringLiteral("\"%1\" must be an array").arg(field));
        return false;
    }

    const QJsonArray array = value.toArray();
    for (int index = 0; index < array.size(); ++index) {
        const QJsonValue entry = array.at(index);
        if (!entry.isString()) {
            assignError(error, QStringLiteral("\"%1\" must only contain strings").arg(field));
            return false;
        }

        const QString raw = entry.toString();
        const QString trimmed = raw.trimmed();
        const QString fallback = QStringLiteral("%1 %2").arg(singular).arg(index + 1);
        const QString name = uniqueName(trimmed, names, fallback);

        if (trimmed.isEmpty()) {
            warnings << QStringLiteral("\"%1\"[%2]: blank name replaced with \"%3\"")
                            .arg(field).arg(index).arg(name);
        } else if (name != trimmed) {
            warnings << QStringLiteral("\"%1\"[%2]: duplicate name \"%3\" renamed to \"%4\"")
                            .arg(field).arg(index).arg(trimmed, name);
        } else if (raw != trimmed) {
            warnings << QStringLiteral("\"%1\"[%2]: trimmed surrounding whitespace from \"%3\"")
                            .arg(field).arg(index).arg(raw);
        }
        names << name;
    }
    return true;
}

// The old app wrote whatever toInt() produced: fractions and out-of-int-range
// values silently became 0, and negative ranks survived. Map all of those back
// to "not recorded" and tell the caller that the cell was repaired.
int repairedRank(double value, bool *repaired)
{
    const double maxRank = static_cast<double>(std::numeric_limits<int>::max());
    if (!std::isfinite(value) || value < 0.0 || value > maxRank
        || std::floor(value) != value) {
        *repaired = true;
        return 0;
    }
    return static_cast<int>(value);
}

double repairedScore(double value, bool *repaired)
{
    if (!std::isfinite(value) || value < 0.0) {
        *repaired = true;
        return 0.0;
    }
    return value;
}

bool readStudentFile(const QString &filePath, Student &student, QStringList &warnings,
                     QString *error)
{
    QJsonObject object;
    if (!readJsonObject(filePath, object, error))
        return false;

    const QString shownPath = displayPath(filePath);
    student = Student();
    student.id = QFileInfo(filePath).completeBaseName();

    const QJsonValue nameValue = object.value(QStringLiteral("name"));
    if (!nameValue.isUndefined() && !nameValue.isString()) {
        assignError(error, QStringLiteral("%1: \"name\" must be a string").arg(shownPath));
        return false;
    }
    const QString rawName = nameValue.toString();
    const QString trimmedName = rawName.trimmed();
    if (trimmedName.isEmpty()) {
        student.name = student.id;
        warnings << QStringLiteral("%1: empty name replaced with the file id \"%2\"")
                        .arg(shownPath, student.name);
    } else {
        student.name = trimmedName;
        if (trimmedName != rawName) {
            warnings << QStringLiteral("%1: trimmed surrounding whitespace from the name")
                            .arg(shownPath);
        }
    }

    const QJsonValue dataValue = object.value(QStringLiteral("data"));
    if (!dataValue.isUndefined() && !dataValue.isArray()) {
        assignError(error, QStringLiteral("%1: \"data\" must be an array").arg(shownPath));
        return false;
    }

    int repairedCells = 0;
    const QJsonArray examArray = dataValue.toArray();
    for (int examIndex = 0; examIndex < examArray.size(); ++examIndex) {
        const QJsonValue examValue = examArray.at(examIndex);
        if (!examValue.isArray()) {
            assignError(error, QStringLiteral("%1: data[%2] must be an array")
                                   .arg(shownPath).arg(examIndex));
            return false;
        }

        Exam exam;
        const QJsonArray subjectArray = examValue.toArray();
        for (int subjectIndex = 0; subjectIndex < subjectArray.size(); ++subjectIndex) {
            const QJsonValue subjectValue = subjectArray.at(subjectIndex);
            if (!subjectValue.isArray()) {
                assignError(error, QStringLiteral("%1: data[%2][%3] must be an array")
                                       .arg(shownPath).arg(examIndex).arg(subjectIndex));
                return false;
            }

            const QJsonArray values = subjectValue.toArray();
            if (values.size() != 4) {
                assignError(error, QStringLiteral("%1: data[%2][%3] must hold exactly "
                                                  "4 numbers (goalRank, realRank, "
                                                  "goalScore, realScore)")
                                       .arg(shownPath).arg(examIndex).arg(subjectIndex));
                return false;
            }

            double goalRank = 0.0;
            double realRank = 0.0;
            double goalScore = 0.0;
            double realScore = 0.0;
            if (!readNumber(values, 0, goalRank) || !readNumber(values, 1, realRank)
                || !readNumber(values, 2, goalScore) || !readNumber(values, 3, realScore)) {
                assignError(error, QStringLiteral("%1: data[%2][%3] contains a non-numeric value")
                                       .arg(shownPath).arg(examIndex).arg(subjectIndex));
                return false;
            }

            bool repaired = false;
            const int cleanGoalRank = repairedRank(goalRank, &repaired);
            const int cleanRealRank = repairedRank(realRank, &repaired);
            const double cleanGoalScore = repairedScore(goalScore, &repaired);
            const double cleanRealScore = repairedScore(realScore, &repaired);
            if (repaired)
                ++repairedCells;

            // Subject rounds scores to the three decimals the UI can display.
            exam.subjects.emplace_back(cleanGoalRank, cleanRealRank, cleanGoalScore,
                                       cleanRealScore);
        }
        student.exams.push_back(std::move(exam));
    }

    if (repairedCells > 0) {
        warnings << QStringLiteral("%1: repaired %2 cell value(s) that were negative, "
                                   "fractional or out of range")
                        .arg(shownPath).arg(repairedCells);
    }
    return true;
}

QJsonObject studentToJson(const Student &student)
{
    QJsonObject root;
    root.insert(QStringLiteral("name"), student.name);

    QJsonArray examArray;
    for (const Exam &exam : student.exams) {
        QJsonArray subjectArray;
        for (const Subject &subject : exam.subjects) {
            QJsonArray values;
            values.append(subject.goalRank());
            values.append(subject.realRank());
            values.append(subject.goalScore());
            values.append(subject.realScore());
            subjectArray.append(values);
        }
        examArray.append(subjectArray);
    }
    root.insert(QStringLiteral("data"), examArray);
    return root;
}
}

Database::Database(const QString &setPath)
    : m_path(setPath)
{
}

const Subject *Database::cell(int studentIndex, int examIndex, int subjectIndex) const
{
    if (studentIndex < 0 || studentIndex >= static_cast<int>(m_students.size()))
        return nullptr;
    const Student &student = m_students[static_cast<std::size_t>(studentIndex)];
    if (examIndex < 0 || examIndex >= static_cast<int>(student.exams.size()))
        return nullptr;
    const Exam &exam = student.exams[static_cast<std::size_t>(examIndex)];
    if (subjectIndex < 0 || subjectIndex >= static_cast<int>(exam.subjects.size()))
        return nullptr;
    return &exam.subjects[static_cast<std::size_t>(subjectIndex)];
}

bool Database::setCell(int studentIndex, int examIndex, int subjectIndex,
                       const Subject &subject)
{
    if (studentIndex < 0 || studentIndex >= static_cast<int>(m_students.size()))
        return false;
    Student &student = m_students[static_cast<std::size_t>(studentIndex)];
    if (examIndex < 0 || examIndex >= static_cast<int>(student.exams.size()))
        return false;
    Exam &exam = student.exams[static_cast<std::size_t>(examIndex)];
    if (subjectIndex < 0 || subjectIndex >= static_cast<int>(exam.subjects.size()))
        return false;
    exam.subjects[static_cast<std::size_t>(subjectIndex)] = subject;
    m_dirty = true;
    return true;
}

int Database::indexOfStudent(const QString &id) const
{
    for (std::size_t index = 0; index < m_students.size(); ++index) {
        if (m_students[index].id == id)
            return static_cast<int>(index);
    }
    return -1;
}

bool Database::isValidStudentId(const QString &id)
{
    if (id.isEmpty() || id != id.trimmed())
        return false;
    // A dot is rejected so the file name can be mapped back to the id without
    // ambiguity, and so Windows never strips a trailing dot.
    if (id.contains(QLatin1Char('.')))
        return false;

    static const QString forbidden = QStringLiteral("/\\:*?\"<>|");
    for (const QChar character : id) {
        if (character.unicode() < 0x20 || forbidden.contains(character))
            return false;
    }

    static const QStringList reservedNames = {
        QStringLiteral("CON"), QStringLiteral("PRN"), QStringLiteral("AUX"),
        QStringLiteral("NUL"), QStringLiteral("COM1"), QStringLiteral("COM2"),
        QStringLiteral("COM3"), QStringLiteral("COM4"), QStringLiteral("COM5"),
        QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"),
        QStringLiteral("LPT3"), QStringLiteral("LPT4"), QStringLiteral("LPT5"),
        QStringLiteral("LPT6"), QStringLiteral("LPT7"), QStringLiteral("LPT8"),
        QStringLiteral("LPT9")};
    return !reservedNames.contains(id.toUpper());
}

bool Database::readAll(QString *error, QStringList *warnings)
{
    if (warnings != nullptr)
        warnings->clear();

    QJsonObject basic;
    if (!readJsonObject(QDir::cleanPath(m_path + QStringLiteral("/basic.json")), basic, error))
        return false;

    QStringList warningsFound;
    QStringList subjects;
    QStringList exams;
    if (!readNameList(basic.value(QStringLiteral("subjects")), QStringLiteral("subjects"),
                      QStringLiteral("Subject"), subjects, warningsFound, error))
        return false;
    if (!readNameList(basic.value(QStringLiteral("exams")), QStringLiteral("exams"),
                      QStringLiteral("Exam"), exams, warningsFound, error))
        return false;

    std::vector<Student> students;
    QHash<QString, QByteArray> ownedFiles;
    const QDir studentsDir(QDir::cleanPath(m_path + QStringLiteral("/students_data")));
    const QStringList files = studentsDir.entryList(QStringList() << QStringLiteral("*.json"),
                                                    QDir::Files | QDir::NoDotAndDotDot,
                                                    QDir::Name);
    for (const QString &fileName : files) {
        Student student;
        if (!readStudentFile(studentsDir.filePath(fileName), student, warningsFound, error))
            return false;
        students.push_back(std::move(student));
        ownedFiles.insert(fileName, fileContentHash(studentsDir.filePath(fileName)));
    }

    // Never drop recorded rows or columns. basic.json can be shorter than the
    // student grids (partial restore, old unsaved deletes, hand edits); grow
    // the metadata with unique placeholder names instead of truncating data.
    int examCount = static_cast<int>(exams.size());
    int subjectCount = static_cast<int>(subjects.size());
    for (const Student &student : students) {
        examCount = qMax(examCount, static_cast<int>(student.exams.size()));
        for (const Exam &exam : student.exams)
            subjectCount = qMax(subjectCount, static_cast<int>(exam.subjects.size()));
    }

    while (static_cast<int>(exams.size()) < examCount) {
        const QString base = QStringLiteral("Exam %1").arg(exams.size() + 1);
        const QString name = uniqueName(base, exams, base);
        warningsFound << QStringLiteral("basic.json: added missing exam name \"%1\" to match "
                                        "the student data").arg(name);
        exams << name;
    }
    while (static_cast<int>(subjects.size()) < subjectCount) {
        const QString base = QStringLiteral("Subject %1").arg(subjects.size() + 1);
        const QString name = uniqueName(base, subjects, base);
        warningsFound << QStringLiteral("basic.json: added missing subject name \"%1\" to match "
                                        "the student data").arg(name);
        subjects << name;
    }

    for (Student &student : students) {
        student.exams.resize(static_cast<std::size_t>(examCount));
        for (Exam &exam : student.exams)
            exam.subjects.resize(static_cast<std::size_t>(subjectCount));
    }

    m_students = std::move(students);
    m_subjects = subjects;
    m_exams = exams;
    m_ownedStudentFiles = ownedFiles;
    m_dirty = false;
    if (warnings != nullptr)
        *warnings = warningsFound;
    return true;
}

bool Database::writeAll(QString *error)
{
    const QString base = QDir::cleanPath(m_path);
    const QString studentsPath = base + QStringLiteral("/students_data");
    if (!QDir().mkpath(studentsPath)) {
        assignError(error, QStringLiteral("Could not create directory %1")
                               .arg(displayPath(studentsPath)));
        return false;
    }

    QJsonObject basic;
    basic.insert(QStringLiteral("subjects"), QJsonArray::fromStringList(m_subjects));
    basic.insert(QStringLiteral("exams"), QJsonArray::fromStringList(m_exams));
    if (!writeJsonObject(base + QStringLiteral("/basic.json"), basic, error))
        return false;

    QHash<QString, QByteArray> expectedFiles;
    QSet<QString> expectedCanonicalPaths;
    for (const Student &student : m_students) {
        const QString fileName = student.id + QStringLiteral(".json");
        const QString filePath = QDir::cleanPath(studentsPath + QLatin1Char('/') + fileName);
        if (!writeJsonObject(filePath, studentToJson(student), error))
            return false;
        expectedFiles.insert(fileName, fileContentHash(filePath));
        const QString canonical = QFileInfo(filePath).canonicalFilePath();
        if (!canonical.isEmpty())
            expectedCanonicalPaths.insert(canonical);
    }

    // Remove files that belonged to the loaded class and whose student was
    // deleted here. Files that were never part of the class (for example
    // hand-made backups), files whose content changed outside the app, and
    // paths now occupied by a case-variant new student are left alone.
    QDir studentsDir(studentsPath);
    for (auto it = m_ownedStudentFiles.cbegin(); it != m_ownedStudentFiles.cend(); ++it) {
        const QString &fileName = it.key();
        if (expectedFiles.contains(fileName))
            continue;
        const QString filePath = studentsDir.filePath(fileName);
        const QFileInfo info(filePath);
        if (!info.exists())
            continue;
        if (info.isFile()) {
            // On case-insensitive file systems "a1.json" and "A1.json" are the
            // same path. If a new student now owns that path, keep the file.
            const QString canonical = info.canonicalFilePath();
            if (!canonical.isEmpty() && expectedCanonicalPaths.contains(canonical))
                continue;
            // Content changed since we loaded/wrote it: treat it as an
            // external file rather than deleting somebody else's data.
            if (fileContentHash(filePath) != it.value())
                continue;
        }
        if (!studentsDir.remove(fileName)) {
            assignError(error, QStringLiteral("Could not remove data file of a deleted "
                                              "student: %1").arg(displayPath(filePath)));
            return false;
        }
    }

    m_ownedStudentFiles = expectedFiles;
    m_dirty = false;
    return true;
}

bool Database::addStudent(const QString &name, const QString &id,
                          const SubjectMatrix &scoresByExam, QString *error)
{
    const QString cleanName = name.trimmed();
    const QString cleanId = id.trimmed();
    if (cleanId.isEmpty()) {
        assignError(error, QStringLiteral("Student's id can't be empty"));
        return false;
    }
    if (!isValidStudentId(cleanId)) {
        assignError(error, QStringLiteral("Student's id is not a valid file name: avoid '.', "
                                          "path separators and the characters /\\:*?\"<>|"));
        return false;
    }
    if (cleanName.isEmpty()) {
        assignError(error, QStringLiteral("Student's name can't be empty"));
        return false;
    }
    // Windows file names are case-insensitive, so "A" and "a" would overwrite
    // each other on save. Reject case-only duplicates everywhere so a class
    // behaves the same on every platform.
    for (const Student &existing : m_students) {
        if (existing.id.compare(cleanId, Qt::CaseInsensitive) == 0) {
            assignError(error, QStringLiteral("Student already exists"));
            return false;
        }
    }
    if (scoresByExam.size() != static_cast<std::size_t>(m_exams.size())) {
        assignError(error, QStringLiteral("Internal error: score grid does not match the exams"));
        return false;
    }
    for (const auto &row : scoresByExam) {
        if (row.size() != static_cast<std::size_t>(m_subjects.size())) {
            assignError(error,
                        QStringLiteral("Internal error: score grid does not match the subjects"));
            return false;
        }
    }

    Student student(cleanName, cleanId);
    student.exams.resize(static_cast<std::size_t>(m_exams.size()));
    for (std::size_t examIndex = 0; examIndex < scoresByExam.size(); ++examIndex)
        student.exams[examIndex].subjects = scoresByExam[examIndex];
    m_students.push_back(std::move(student));
    m_dirty = true;
    return true;
}

bool Database::addExam(const QString &name, const SubjectMatrix &scoresByStudent,
                       QString *error)
{
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        assignError(error, QStringLiteral("Exam name can't be empty"));
        return false;
    }
    if (m_exams.contains(cleanName)) {
        assignError(error, QStringLiteral("Exam already exists"));
        return false;
    }
    if (scoresByStudent.size() != m_students.size()) {
        assignError(error,
                    QStringLiteral("Internal error: score grid does not match the students"));
        return false;
    }
    for (const auto &row : scoresByStudent) {
        if (row.size() != static_cast<std::size_t>(m_subjects.size())) {
            assignError(error,
                        QStringLiteral("Internal error: score grid does not match the subjects"));
            return false;
        }
    }

    for (std::size_t studentIndex = 0; studentIndex < m_students.size(); ++studentIndex) {
        Exam exam;
        exam.subjects = scoresByStudent[studentIndex];
        m_students[studentIndex].exams.push_back(std::move(exam));
    }
    m_exams << cleanName;
    m_dirty = true;
    return true;
}

bool Database::addSubject(const QString &name, const SubjectMatrix &scoresByExamStudent,
                          QString *error)
{
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        assignError(error, QStringLiteral("Subject name can't be empty"));
        return false;
    }
    if (m_subjects.contains(cleanName)) {
        assignError(error, QStringLiteral("Subject already exists"));
        return false;
    }
    if (scoresByExamStudent.size() != static_cast<std::size_t>(m_exams.size())) {
        assignError(error,
                    QStringLiteral("Internal error: score grid does not match the exams"));
        return false;
    }
    for (const auto &row : scoresByExamStudent) {
        if (row.size() != m_students.size()) {
            assignError(error,
                        QStringLiteral("Internal error: score grid does not match the students"));
            return false;
        }
    }

    for (int examIndex = 0; examIndex < m_exams.size(); ++examIndex) {
        for (std::size_t studentIndex = 0; studentIndex < m_students.size(); ++studentIndex) {
            if (static_cast<std::size_t>(examIndex)
                >= m_students[studentIndex].exams.size())
                continue;
            m_students[studentIndex].exams[static_cast<std::size_t>(examIndex)]
                .subjects.push_back(scoresByExamStudent[static_cast<std::size_t>(examIndex)]
                                                           [studentIndex]);
        }
    }
    m_subjects << cleanName;
    m_dirty = true;
    return true;
}

bool Database::deleteStudent(const QString &id)
{
    for (std::size_t index = 0; index < m_students.size(); ++index) {
        if (m_students[index].id == id) {
            m_students.erase(m_students.begin() + static_cast<std::ptrdiff_t>(index));
            m_dirty = true;
            return true;
        }
    }
    return false;
}

bool Database::deleteExam(const QString &name)
{
    const int index = m_exams.indexOf(name);
    if (index < 0)
        return false;

    m_exams.removeAt(index);
    for (Student &student : m_students) {
        if (index < static_cast<int>(student.exams.size()))
            student.exams.erase(student.exams.begin() + index);
    }
    m_dirty = true;
    return true;
}

bool Database::deleteSubject(const QString &name)
{
    const int index = m_subjects.indexOf(name);
    if (index < 0)
        return false;

    m_subjects.removeAt(index);
    for (Student &student : m_students) {
        for (Exam &exam : student.exams) {
            if (index < static_cast<int>(exam.subjects.size()))
                exam.subjects.erase(exam.subjects.begin() + index);
        }
    }
    m_dirty = true;
    return true;
}
