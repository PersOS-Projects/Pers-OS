#include <QApplication>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
class Expression
{
public:
    Expression(QString text, bool degrees) : text_(std::move(text)), degrees_(degrees)
    {
        text_.replace(QChar(u'×'), '*').replace(QChar(u'÷'), '/')
            .replace(QChar(u'−'), '-').replace(QChar(u'π'), QStringLiteral("pi"));
    }

    double evaluate()
    {
        const double value = sum();
        if (peek() != QChar())
            throw std::runtime_error("Unexpected input");
        if (!std::isfinite(value))
            throw std::runtime_error("Result is outside the real number range");
        return value;
    }

private:
    QChar peek()
    {
        while (pos_ < text_.size() && text_[pos_].isSpace())
            ++pos_;
        return pos_ < text_.size() ? text_[pos_] : QChar();
    }

    bool take(QChar token)
    {
        if (peek() != token)
            return false;
        ++pos_;
        return true;
    }

    double sum()
    {
        double value = product();
        for (;;) {
            if (take('+'))
                value += product();
            else if (take('-'))
                value -= product();
            else
                return value;
        }
    }

    double product()
    {
        double value = unary();
        for (;;) {
            if (take('*')) {
                value *= unary();
            } else if (take('/')) {
                const double divisor = unary();
                if (divisor == 0)
                    throw std::runtime_error("Cannot divide by zero");
                value /= divisor;
            } else {
                return value;
            }
        }
    }

    double unary()
    {
        if (take('+'))
            return unary();
        if (take('-'))
            return -unary();
        double value = atom();
        while (take('%'))
            value /= 100;
        if (take('^'))
            value = std::pow(value, unary());
        return value;
    }

    double parenthesized()
    {
        if (!take('('))
            throw std::runtime_error("Expected an opening parenthesis");
        const double value = sum();
        if (!take(')'))
            throw std::runtime_error("Expected a closing parenthesis");
        return value;
    }

    double atom()
    {
        if (peek() == '(')
            return parenthesized();

        constexpr double pi = 3.14159265358979323846;
        const qsizetype start = pos_;
        while (pos_ < text_.size() && text_[pos_].isLetter())
            ++pos_;
        if (pos_ != start) {
            const QString name = text_.mid(start, pos_ - start).toLower();
            if (name == "pi")
                return pi;
            if (name == "e")
                return std::exp(1.0);
            const double value = parenthesized();
            if (name == "sqrt")
                return std::sqrt(value);
            if (name == "ln")
                return std::log(value);
            if (name == "log")
                return std::log10(value);
            const double angle = degrees_ ? std::remainder(value, 360.0) * (pi / 180.0) : value;
            if (name == "sin")
                return std::sin(angle);
            if (name == "cos")
                return std::cos(angle);
            if (name == "tan") {
                if (std::abs(std::cos(angle)) < 1e-15)
                    throw std::runtime_error("Tangent is undefined at this angle");
                return std::tan(angle);
            }
            throw std::runtime_error("Unknown function");
        }

        const auto readDigits = [this] {
            while (pos_ < text_.size() && text_[pos_].isDigit())
                ++pos_;
        };
        readDigits();
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            readDigits();
        }
        if (pos_ != start && pos_ < text_.size() && text_[pos_].toLower() == 'e') {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-'))
                ++pos_;
            readDigits();
        }
        bool ok = false;
        const double value = text_.mid(start, pos_ - start).toDouble(&ok);
        if (!ok)
            throw std::runtime_error("Expected a number or function");
        return value;
    }

    QString text_;
    bool degrees_;
    qsizetype pos_ = 0;
};

class Calculator final : public QWidget
{
public:
    Calculator()
    {
        setWindowTitle("Pers Calculator");
        resize(720, 470);
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(18, 18, 18, 18);
        root->setSpacing(12);
        auto *toolbar = new QHBoxLayout;
        auto *standard = new QPushButton("Standard");
        auto *scientific = new QPushButton("Scientific");
        standard->setCheckable(true);
        scientific->setCheckable(true);
        standard->setChecked(true);
        toolbar->addWidget(standard);
        toolbar->addWidget(scientific);
        toolbar->addStretch();
        units_ = new QComboBox;
        units_->addItems({"Degrees", "Radians"});
        units_->setAccessibleName("Angle units");
        units_->hide();
        toolbar->addWidget(units_);
        root->addLayout(toolbar);

        auto *body = new QHBoxLayout;
        body->setSpacing(16);
        root->addLayout(body, 1);
        auto *left = new QVBoxLayout;
        body->addLayout(left, 3);
        expression_ = new QLineEdit;
        expression_->setMaxLength(256);
        expression_->setPlaceholderText("0");
        expression_->setAlignment(Qt::AlignRight);
        expression_->setAccessibleName("Expression");
        left->addWidget(expression_);
        result_ = new QLabel(" ");
        result_->setObjectName("result");
        result_->setAlignment(Qt::AlignRight);
        result_->setWordWrap(true);
        result_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        left->addWidget(result_);

        auto *science = new QWidget;
        auto *scienceGrid = new QGridLayout(science);
        scienceGrid->setContentsMargins(0, 0, 0, 0);
        const QStringList scienceLabels{"sin", "cos", "tan", "√", "ln", "log", "π", "xʸ"};
        const QStringList scienceTokens{"sin(", "cos(", "tan(", "sqrt(", "ln(", "log(", "π", "^"};
        for (int i = 0; i < scienceLabels.size(); ++i)
            addKey(scienceGrid, scienceLabels[i], scienceTokens[i], i / 4, i % 4);
        science->hide();
        left->addWidget(science);
        connect(standard, &QPushButton::clicked, this, [=] {
            standard->setChecked(true);
            scientific->setChecked(false);
            science->hide();
            units_->hide();
        });
        connect(scientific, &QPushButton::clicked, this, [=] {
            standard->setChecked(false);
            scientific->setChecked(true);
            science->show();
            units_->show();
        });

        auto *keys = new QGridLayout;
        const QStringList labels{
            "C", "(", ")", "÷", "7", "8", "9", "×", "4", "5", "6", "−",
            "1", "2", "3", "+", "0", ".", "%", "⌫"
        };
        for (int i = 0; i < labels.size(); ++i)
            addKey(keys, labels[i], labels[i], i / 4, i % 4);
        auto *equals = new QPushButton("=");
        equals->setObjectName("equals");
        equals->setMinimumHeight(38);
        connect(equals, &QPushButton::clicked, this, &Calculator::calculate);
        keys->addWidget(equals, 5, 0, 1, 4);
        left->addLayout(keys);
        left->addStretch();

        auto *right = new QVBoxLayout;
        body->addLayout(right, 2);
        auto *historyHeader = new QHBoxLayout;
        historyHeader->addWidget(new QLabel("History"));
        historyHeader->addStretch();
        auto *clearHistory = new QPushButton("Clear");
        historyHeader->addWidget(clearHistory);
        right->addLayout(historyHeader);
        history_ = new QListWidget;
        history_->setAccessibleName("Calculation history");
        history_->setWordWrap(true);
        right->addWidget(history_, 1);
        connect(clearHistory, &QPushButton::clicked, history_, &QListWidget::clear);
        connect(history_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
            expression_->setText(item->data(Qt::UserRole).toString());
            units_->setCurrentIndex(item->data(Qt::UserRole + 1).toInt());
            result_->setText(" ");
            expression_->setFocus();
        });
        connect(expression_, &QLineEdit::returnPressed, this, &Calculator::calculate);
        expression_->setFocus();

        setStyleSheet(R"CSS(
            QWidget { background: #141b1d; color: #e4eeee; }
            QLineEdit, QListWidget { background: #1c2628; border: 1px solid #344345; border-radius: 8px; padding: 8px; }
            QLineEdit { font-size: 24px; padding: 12px; }
            QLabel#result { color: #76ddce; font-size: 17px; }
            QPushButton, QComboBox { background: #263234; border: 1px solid #364749; border-radius: 7px; padding: 6px 10px; }
            QPushButton:hover, QPushButton:checked { background: #34494a; }
            QPushButton:focus, QComboBox:focus, QLineEdit:focus { border-color: #57cabc; }
            QPushButton#equals { background: #40c7b5; color: #082623; font-weight: bold; }
            QPushButton#equals:hover { background: #77dfd0; }
            QListWidget::item { padding: 5px; }
            QListWidget::item:selected { background: #34494a; }
        )CSS");
    }

private:
    void addKey(QGridLayout *grid, const QString &label, const QString &token, int row, int column)
    {
        auto *key = new QPushButton(label);
        key->setMinimumHeight(36);
        if (token == "⌫")
            key->setAccessibleName("Backspace");
        if (token == "%")
            key->setToolTip("Divide the preceding value by 100");
        connect(key, &QPushButton::clicked, this, [this, token] {
            if (token == "C") {
                expression_->clear();
                result_->setText(" ");
            } else if (token == "⌫") {
                expression_->backspace();
            } else {
                expression_->insert(token);
            }
            expression_->setFocus();
        });
        grid->addWidget(key, row, column);
    }

    void calculate()
    {
        const QString input = expression_->text().trimmed();
        if (input.isEmpty())
            return;
        try {
            const int units = units_->currentIndex();
            const QString answer = QString::number(Expression(input, units == 0).evaluate(), 'g', 16);
            result_->setText(answer);
            auto *item = new QListWidgetItem(input + " =\n" + answer);
            item->setData(Qt::UserRole, input);
            item->setData(Qt::UserRole + 1, units);
            history_->insertItem(0, item);
            if (history_->count() > 100)
                delete history_->takeItem(100);
        } catch (const std::runtime_error &error) {
            result_->setText(QString::fromUtf8(error.what()));
        }
    }

    QLineEdit *expression_;
    QLabel *result_;
    QListWidget *history_;
    QComboBox *units_;
};
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("Pers Calculator");
    app.setDesktopFileName("pers-calculator");
    Calculator calculator;
    calculator.show();
    return app.exec();
}
