#ifndef STUDENT_H
#define STUDENT_H

#include <optional>
#include <vector>

#include <QString>

// Scores are stored in points and displayed with up to three decimals.
// Ranks are 1-based; 0 means "not recorded". A target (goal) is only
// meaningful when both its target score and its target rank exist.
QString formatScore(double value);

class Subject
{
public:
    Subject() = default;
    Subject(int goalRank, int realRank, double goalScore, double realScore);

    int goalRank() const { return m_goalRank; }
    int realRank() const { return m_realRank; }
    double goalScore() const { return m_goalScore; }
    double realScore() const { return m_realScore; }

    bool hasGoal() const { return m_goalRank > 0 && m_goalScore > 0.0; }
    bool hasActual() const { return m_realRank > 0 || m_realScore > 0.0; }

    // "actual score,actual rank" or
    // "actual score/target score,actual rank/target rank".
    QString toText() const;

    // Empty text means an empty subject. Returns nullopt for malformed text.
    static std::optional<Subject> fromText(const QString &text);

private:
    int m_goalRank = 0;
    int m_realRank = 0;
    double m_goalScore = 0.0;
    double m_realScore = 0.0;
};

// Rows/columns of scores. The meaning of each dimension is documented by
// the Database method that consumes the matrix.
using SubjectMatrix = std::vector<std::vector<Subject>>;

class Exam
{
public:
    std::vector<Subject> subjects;
};

class Student
{
public:
    Student() = default;
    Student(QString name, QString id);

    QString name;
    QString id;
    std::vector<Exam> exams;
};

#endif // STUDENT_H
