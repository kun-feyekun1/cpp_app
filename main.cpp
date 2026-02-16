#include <QApplication>
#include <QMainWindow>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QGroupBox>
#include <QSpinBox>
#include <QTabWidget>
#include <QPlainTextEdit>

#include "system.h"

// ---------------------------
// Simple unit test harness
// ---------------------------
static void runTests() {
    AccountStore a("test_accounts.csv");
    WorkerStore w("test_workers.csv");
    RequestStore r("test_requests.csv");
    auto audit = std::make_unique<CsvAuditLogger>("test_audit.csv");
    AAUServiceSystem sys(std::move(a), std::move(w), std::move(r), std::move(audit));

    sys.loadAll();
    sys.ensureDemoData();
    sys.saveAll();

    if (!sys.login("admin","admin")) throw std::runtime_error("Test login failed");
    auto id = sys.createNetworkIssue("WiFi down", "No internet in CS building", "CS Building");
    if (id.empty()) throw std::runtime_error("Test create request failed");
    if (!sys.autoAssign(id)) throw std::runtime_error("Test autoAssign failed");
    sys.applySlaToAll();
    sys.saveAll();
    sys.logout();
}

// ---------------------------
// Login Dialog
// ---------------------------
class LoginDialog : public QDialog {
    Q_OBJECT
private:
    AAUServiceSystem& sys_;
    QLineEdit* user_;
    QLineEdit* pass_;
public:
    explicit LoginDialog(AAUServiceSystem& sys) : sys_(sys) {
        setWindowTitle("AAU Service System - Login");

        auto* layout = new QVBoxLayout();
        auto* form = new QFormLayout();

        user_ = new QLineEdit();
        pass_ = new QLineEdit();
        pass_->setEchoMode(QLineEdit::Password);

        form->addRow("Username:", user_);
        form->addRow("Password:", pass_);

        auto* btnRow = new QHBoxLayout();
        auto* loginBtn = new QPushButton("Login");
        auto* cancelBtn = new QPushButton("Cancel");
        btnRow->addWidget(loginBtn);
        btnRow->addWidget(cancelBtn);

        layout->addLayout(form);
        layout->addLayout(btnRow);
        setLayout(layout);

        connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
        connect(loginBtn, &QPushButton::clicked, this, [this](){
            if (sys_.login(user_->text().toStdString(), pass_->text().toStdString())) {
                accept();
            } else {
                QMessageBox::warning(this, "Login failed", "Invalid username or password.");
            }
        });
    }
};

// ---------------------------
// Main Window (Dashboard)
// ---------------------------
class MainWindow : public QMainWindow {
    Q_OBJECT
private:
    AAUServiceSystem& sys_;

    // UI
    QTabWidget* tabs_;
    QTableWidget* table_;
    QLabel* pageLabel_;
    QSpinBox* pageSize_;
    int page_ = 1;

    // Filters
    QComboBox* statusFilter_;
    QComboBox* typeFilter_;
    QLineEdit* textFilter_;

    // Create request form
    QComboBox* createType_;
    QLineEdit* createTitle_;
    QPlainTextEdit* createDesc_;
    QLineEdit* extra1_;
    QLineEdit* extra2_;

    // Reports
    QLabel* reportLabel_;

public:
    explicit MainWindow(AAUServiceSystem& sys) : sys_(sys) {
        setWindowTitle("AAU Service System (Dorm/Cafeteria/Library/Network) - GUI");
        resize(1100, 650);

        tabs_ = new QTabWidget();
        setCentralWidget(tabs_);

        tabs_->addTab(buildRequestsTab(), "Requests");
        tabs_->addTab(buildCreateTab(), "Create Request");
        tabs_->addTab(buildReportsTab(), "Reports");
        tabs_->addTab(buildAuditTab(), "Audit");

        refreshTable();
        refreshReports();
    }

    QWidget* buildRequestsTab() {
        auto* w = new QWidget();
        auto* root = new QVBoxLayout();

        // Filters group
        auto* fg = new QGroupBox("Search & Filters");
        auto* fl = new QHBoxLayout();

        statusFilter_ = new QComboBox();
        statusFilter_->addItem("Any");
        statusFilter_->addItem("Open");
        statusFilter_->addItem("Assigned");
        statusFilter_->addItem("InProgress");
        statusFilter_->addItem("Resolved");
        statusFilter_->addItem("Closed");

        typeFilter_ = new QComboBox();
        typeFilter_->addItem("Any");
        typeFilter_->addItem("DormRepair");
        typeFilter_->addItem("NetworkIssue");
        typeFilter_->addItem("CafeteriaIssue");
        typeFilter_->addItem("LibrarySystem");

        textFilter_ = new QLineEdit();
        textFilter_->setPlaceholderText("Search in title/description...");

        auto* applyBtn = new QPushButton("Apply");
        auto* slaBtn = new QPushButton("Apply SLA Rules");
        auto* saveBtn = new QPushButton("Save");
        auto* assignBtn = new QPushButton("Auto-Assign Selected (Admin)");
        auto* startBtn = new QPushButton("Start Work (Worker/Admin)");
        auto* resolveBtn = new QPushButton("Resolve (Worker/Admin)");
        auto* closeBtn = new QPushButton("Close (Worker/Admin)");

        fl->addWidget(new QLabel("Status:"));
        fl->addWidget(statusFilter_);
        fl->addWidget(new QLabel("Type:"));
        fl->addWidget(typeFilter_);
        fl->addWidget(textFilter_);
        fl->addWidget(applyBtn);
        fl->addWidget(slaBtn);
        fl->addWidget(assignBtn);
        fl->addWidget(startBtn);
        fl->addWidget(resolveBtn);
        fl->addWidget(closeBtn);
        fl->addWidget(saveBtn);

        fg->setLayout(fl);
        root->addWidget(fg);

        // Table
        table_ = new QTableWidget();
        table_->setColumnCount(8);
        table_->setHorizontalHeaderLabels({"ID","Type","Title","Status","Severity","CreatedBy","CreatedAt(unix)","AssignedWorker"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setSelectionMode(QAbstractItemView::SingleSelection);
        root->addWidget(table_);

        // Pagination
        auto* pg = new QHBoxLayout();
        auto* prevBtn = new QPushButton("Prev");
        auto* nextBtn = new QPushButton("Next");
        pageLabel_ = new QLabel("Page 1");
        pageSize_ = new QSpinBox();
        pageSize_->setRange(5, 100);
        pageSize_->setValue(15);

        pg->addWidget(prevBtn);
        pg->addWidget(nextBtn);
        pg->addWidget(pageLabel_);
        pg->addStretch();
        pg->addWidget(new QLabel("Page size:"));
        pg->addWidget(pageSize_);
        root->addLayout(pg);

        w->setLayout(root);

        connect(applyBtn, &QPushButton::clicked, this, [this](){ page_=1; refreshTable(); });
        connect(slaBtn, &QPushButton::clicked, this, [this](){
            sys_.applySlaToAll();
            refreshTable();
            refreshReports();
        });
        connect(saveBtn, &QPushButton::clicked, this, [this](){
            sys_.saveAll();
            QMessageBox::information(this, "Saved", "All data saved to CSV.");
        });

        connect(prevBtn, &QPushButton::clicked, this, [this](){
            if (page_>1) { --page_; refreshTable(); }
        });
        connect(nextBtn, &QPushButton::clicked, this, [this](){
            ++page_;
            refreshTable();
        });

        connect(assignBtn, &QPushButton::clicked, this, [this](){
            auto id = selectedRequestId();
            if (id.empty()) return;
            if (!sys_.autoAssign(id)) QMessageBox::warning(this,"Assign failed","No permission or no suitable worker.");
            refreshTable();
        });

        connect(startBtn, &QPushButton::clicked, this, [this](){
            auto id = selectedRequestId();
            if (id.empty()) return;
            if (!sys_.startWork(id)) QMessageBox::warning(this,"Start failed","Permission denied or invalid state.");
            refreshTable();
        });

        connect(resolveBtn, &QPushButton::clicked, this, [this](){
            auto id = selectedRequestId();
            if (id.empty()) return;
            if (!sys_.resolve(id)) QMessageBox::warning(this,"Resolve failed","Permission denied or invalid state.");
            refreshTable();
        });

        connect(closeBtn, &QPushButton::clicked, this, [this](){
            auto id = selectedRequestId();
            if (id.empty()) return;
            if (!sys_.close(id)) QMessageBox::warning(this,"Close failed","Permission denied or invalid state.");
            refreshTable();
            refreshReports();
        });

        return w;
    }

    QWidget* buildCreateTab() {
        auto* w = new QWidget();
        auto* root = new QVBoxLayout();

        auto* form = new QFormLayout();

        createType_ = new QComboBox();
        createType_->addItem("DormRepair");
        createType_->addItem("NetworkIssue");
        createType_->addItem("CafeteriaIssue");
        createType_->addItem("LibrarySystem");

        createTitle_ = new QLineEdit();
        createDesc_ = new QPlainTextEdit();
        extra1_ = new QLineEdit();
        extra2_ = new QLineEdit();

        form->addRow("Type:", createType_);
        form->addRow("Title:", createTitle_);
        form->addRow("Description:", createDesc_);
        form->addRow("Extra 1:", extra1_);
        form->addRow("Extra 2:", extra2_);

        auto* hint = new QLabel(
            "Extra fields meaning:\n"
            "- DormRepair: Extra1=Dorm Block (e.g. 'FBE Dorm'), Extra2=Room (e.g. 'B-203')\n"
            "- NetworkIssue: Extra1=Building (e.g. 'CS Building')\n"
            "- CafeteriaIssue: Extra1=Cafeteria name (e.g. 'Main Cafe')\n"
            "- LibrarySystem: Extra1=Branch (e.g. 'Main Library')"
        );

        auto* createBtn = new QPushButton("Create");
        root->addLayout(form);
        root->addWidget(hint);
        root->addWidget(createBtn);
        root->addStretch();
        w->setLayout(root);

        connect(createType_, &QComboBox::currentTextChanged, this, [this](const QString& t){
            if (t=="DormRepair") { extra2_->setEnabled(true); }
            else { extra2_->setEnabled(false); extra2_->clear(); }
        });

        connect(createBtn, &QPushButton::clicked, this, [this](){
            try {
                const std::string type = createType_->currentText().toStdString();
                const std::string title = createTitle_->text().toStdString();
                const std::string desc = createDesc_->toPlainText().toStdString();
                const std::string e1 = extra1_->text().toStdString();
                const std::string e2 = extra2_->text().toStdString();

                std::string id;
                if (type=="DormRepair") id = sys_.createDormRepair(title, desc, e1, e2);
                else if (type=="NetworkIssue") id = sys_.createNetworkIssue(title, desc, e1);
                else if (type=="CafeteriaIssue") id = sys_.createCafeteriaIssue(title, desc, e1);
                else id = sys_.createLibraryIssue(title, desc, e1);

                QMessageBox::information(this, "Created", ("Request created: " + id).c_str());
                createTitle_->clear();
                createDesc_->clear();
                extra1_->clear();
                extra2_->clear();
                refreshTable();
                refreshReports();
            } catch (const std::exception& ex) {
                QMessageBox::warning(this, "Error", ex.what());
            }
        });

        return w;
    }

    QWidget* buildReportsTab() {
        auto* w = new QWidget();
        auto* root = new QVBoxLayout();
        reportLabel_ = new QLabel();
        reportLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        root->addWidget(reportLabel_);
        auto* refreshBtn = new QPushButton("Refresh Reports");
        root->addWidget(refreshBtn);
        root->addStretch();
        w->setLayout(root);

        connect(refreshBtn, &QPushButton::clicked, this, [this](){
            refreshReports();
        });

        return w;
    }

    QWidget* buildAuditTab() {
        auto* w = new QWidget();
        auto* root = new QVBoxLayout();
        auto* box = new QPlainTextEdit();
        box->setReadOnly(true);

        auto* refreshBtn = new QPushButton("Load Audit Log (Admin)");
        root->addWidget(refreshBtn);
        root->addWidget(box);
        w->setLayout(root);

        connect(refreshBtn, &QPushButton::clicked, this, [this, box](){
            auto rows = sys_.auditRaw();
            if (rows.empty()) {
                box->setPlainText("No permission or no audit data.");
                return;
            }
            QString out;
            for (auto& r: rows) {
                if (r.size() < 5) continue;
                out += QString("[%1] actor=%2 action=%3 target=%4 details=%5\n")
                    .arg(QString::fromStdString(r[0]),
                         QString::fromStdString(r[1]),
                         QString::fromStdString(r[2]),
                         QString::fromStdString(r[3]),
                         QString::fromStdString(r[4]));
            }
            box->setPlainText(out);
        });

        return w;
    }

    std::string selectedRequestId() const {
        auto items = table_->selectedItems();
        if (items.empty()) return "";
        return items[0]->text().toStdString();
    }

    RequestFilter readFilter() const {
        RequestFilter f;

        QString s = statusFilter_->currentText();
        if (s != "Any") {
            if (s=="Open") f.status = RequestStatus::Open;
            else if (s=="Assigned") f.status = RequestStatus::Assigned;
            else if (s=="InProgress") f.status = RequestStatus::InProgress;
            else if (s=="Resolved") f.status = RequestStatus::Resolved;
            else if (s=="Closed") f.status = RequestStatus::Closed;
        }

        QString t = typeFilter_->currentText();
        if (t != "Any") f.type = t.toStdString();

        f.containsText = textFilter_->text().toStdString();
        return f;
    }

    void refreshReports() {
        auto c = sys_.statusCounts();
        QString text;
        text += "Weekly-style Snapshot (simple):\n";
        text += QString("Open: %1\nAssigned: %2\nInProgress: %3\nResolved: %4\nClosed: %5\n")
                    .arg(c[0]).arg(c[1]).arg(c[2]).arg(c[3]).arg(c[4]);
        text += "\nTip: If you want real charts, we can add QtCharts easily.\n";
        reportLabel_->setText(text);
    }

    void refreshTable() {
        RequestFilter f = readFilter();
        auto list = sys_.listRequests(f);

        // pagination
        const int size = pageSize_->value();
        const int start = (page_-1)*size;
        const int end = std::min((int)list.size(), start + size);

        if (start >= (int)list.size() && page_>1) {
            page_--;
            return refreshTable();
        }

        table_->setRowCount(0);
        for (int i=start; i<end; ++i) {
            const Request* r = list[i];
            int row = table_->rowCount();
            table_->insertRow(row);

            table_->setItem(row,0,new QTableWidgetItem(QString::fromStdString(r->id())));
            table_->setItem(row,1,new QTableWidgetItem(QString::fromStdString(r->typeName())));
            table_->setItem(row,2,new QTableWidgetItem(QString::fromStdString(r->title())));
            table_->setItem(row,3,new QTableWidgetItem(QString::fromStdString(toString(r->status()))));
            table_->setItem(row,4,new QTableWidgetItem(QString::fromStdString(toString(r->severity()))));
            table_->setItem(row,5,new QTableWidgetItem(QString::fromStdString(r->createdById())));
            table_->setItem(row,6,new QTableWidgetItem(QString::number((long long)r->createdAt().unixSeconds)));
            table_->setItem(row,7,new QTableWidgetItem(QString::fromStdString(r->assignedWorkerId().value_or(""))));
        }

        pageLabel_->setText(QString("Page %1 (showing %2-%3 of %4)")
            .arg(page_)
            .arg(list.empty()?0:start+1)
            .arg(end)
            .arg((int)list.size()));
    }
};

// Qt moc needs this if using Q_OBJECT in a single file build sometimes;
// if your build complains, move classes to headers or remove Q_OBJECT (works here since no signals defined).
#include "main.moc"

int main(int argc, char *argv[]) {
    // (Optional) run tests first
    try {
        runTests();
    } catch (...) {
        // ignore test failures in GUI run, but you can show message if desired
    }

    QApplication app(argc, argv);

    // Real system wiring
    AccountStore accounts("accounts.csv");
    WorkerStore workers("workers.csv");
    RequestStore requests("requests.csv");
    auto audit = std::make_unique<CsvAuditLogger>("audit.csv");
    AAUServiceSystem sys(std::move(accounts), std::move(workers), std::move(requests), std::move(audit));

    sys.loadAll();
    sys.ensureDemoData();
    sys.saveAll();

    LoginDialog login(sys);
    if (login.exec() != QDialog::Accepted) return 0;

    MainWindow win(sys);
    win.show();
    return app.exec();
}



// main.cpp (Qt GUI: Login + Dashboard + Create + Filters + Pagination + Reports + Tests)

// This is the largest file. It’s still beginner-friendly but real GUI code is naturally longer.