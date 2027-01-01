#pragma once
#include <QDialog>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "sbr/doc/Document.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QComboBox;
class QTabWidget;
class QTableWidget;
class QTextBrowser;
class QTimer;
namespace sbr::app {
class MainWindow;
class WallQuantityDialog : public QDialog {
  Q_OBJECT
 public:
  explicit WallQuantityDialog(MainWindow* window);
  void refreshNow();
  void reload();
  Status applyInputs();
  Status exportCsv(const QString& path);
  // Lane persona1b (U-03): closing with inputs not saved asks first (保存して閉じる / 保存しないで閉じる / 戻る).
  void reject() override;
  const std::string& reportJson() const { return report_; }

 private:
  std::string inputs() const;
  void addWall(const std::string& wall);
  void addFloor(const std::string& floor);
  void changed();
  void useTable(const std::string& table);
  MainWindow* window_;
  std::shared_ptr<const doc::Document> snapshot_;
  long long revision_ = 0;
  bool filling_ = false;
  QLineEdit *height_, *wind_, *basis_;
  QComboBox* co_;
  // docs/393 (A1-8): the 準耐力壁等 confirmed not to fail brittle (告示1100号 第三第一号) and its basis.
  QCheckBox* semiBrittle_ = nullptr;
  QComboBox* ratioRounding_ = nullptr;  // lane sectab: 有効壁倍率の端数（切り捨て／四捨五入）
  QLineEdit* semiBrittleBasis_ = nullptr;
  // Lane lw1 (docs/lanes/lw1.md): the ways to tick that are not the law (法ではない（安全側の選び方）), and where each storey's Lw
  // came from (the model's loads, the person's Σw or Lw) with its lines.
  QCheckBox *lwRoundUp_ = nullptr, *lwPerformanceArea_ = nullptr, *lwSnow_ = nullptr;
  QTextBrowser* lwBasis_ = nullptr;
  // Lane colsize (docs/406 その 19): the 柱の小径's way (告示1349号 第一第1項 / 第2項) with Ae and Fc, and what it gives.
  void showColumns();
  QTabWidget* tabs_ = nullptr;
  QWidget* columnPage_ = nullptr;
  QComboBox *columnRoute_ = nullptr, *columnFcRow_ = nullptr;
  QLineEdit *columnAe_ = nullptr, *columnAeSource_ = nullptr, *columnFc_ = nullptr, *columnFcSource_ = nullptr;
  QLabel* columnFcFromMaterials_ = nullptr;
  QTableWidget* columnResults_ = nullptr;
  QTableWidget *floors_, *walls_, *results_, *quarter_ = nullptr;
  class QPushButton* fitWalls_ = nullptr;  // lane wallmove1
  class QPushButton* loads_ = nullptr;  // lane blankwalk1: to 構造・材料の入力 › 荷重, when a load is missing
  QLabel* status_;
  QTextBrowser* notice_;
  QLabel* verdict_ = nullptr;  // lane uiwin5
  QTimer *debounce_, *poll_;
  std::string table_, frame_, report_;
  // Lane guispeed2: the specifications the table offers, as the walls' lists show them, and the table they were read from.
  struct Offered {
    QString name, id, conditions;
    bool combined = false;
  };
  std::vector<Offered> offered_;
  std::optional<std::string> offeredFrom_;
  std::string others_;  // lane mcpaudit2: the read inputs this window has no field for
  std::string savedInputs_;  // lane persona1b (U-03): the inputs as last read or saved
  void fitResults();          // lane persona1b (U-03): the result tables as tall as their rows
};
}  // namespace sbr::app
