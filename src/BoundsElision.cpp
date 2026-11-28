#include "llvm/ADT/APInt.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include <optional>

using namespace llvm;

namespace {

bool traps(const BasicBlock *block) {
    if (!isa<UnreachableInst>(block->getTerminator()))
        return false;
    for (const Instruction &instruction : *block) {
        if (const auto *intrinsic = dyn_cast<IntrinsicInst>(&instruction))
            if (intrinsic->getIntrinsicID() == Intrinsic::trap)
                return true;
    }
    return false;
}

std::optional<APInt> maximumIndex(Value *index, Loop *loop, ScalarEvolution &se) {
    const auto *affine = dyn_cast<SCEVAddRecExpr>(se.getSCEV(index));
    if (!affine || affine->getLoop() != loop || !affine->isAffine())
        return std::nullopt;
    const auto *start = dyn_cast<SCEVConstant>(affine->getStart());
    const auto *step = dyn_cast<SCEVConstant>(affine->getStepRecurrence(se));
    const auto *backedges = dyn_cast<SCEVConstant>(se.getConstantMaxBackedgeTakenCount(loop));
    if (!start || !step || !backedges)
        return std::nullopt;

    unsigned width = index->getType()->getIntegerBitWidth();
    if (width > 64 || step->getAPInt().isNegative() || step->getAPInt().isZero())
        return std::nullopt;

    // Widen before the multiply. A wrapped range cannot justify dropping a trap.
    unsigned wide = width + backedges->getAPInt().getBitWidth() + 1;
    APInt last = start->getAPInt().zext(wide)
        + step->getAPInt().zext(wide) * backedges->getAPInt().zext(wide);
    if (last.getActiveBits() > width)
        return std::nullopt;
    return last.trunc(width);
}

bool impliesLength(Value *condition, bool truth, Value *length, const APInt &last) {
    if (const auto *expression = dyn_cast<BinaryOperator>(condition)) {
        if ((truth && expression->getOpcode() == Instruction::And) ||
            (!truth && expression->getOpcode() == Instruction::Or)) {
            return impliesLength(expression->getOperand(0), truth, length, last)
                || impliesLength(expression->getOperand(1), truth, length, last);
        }
    }
    const auto *cmp = dyn_cast<ICmpInst>(condition);
    if (!cmp)
        return false;
    auto predicate = truth ? cmp->getPredicate() : cmp->getInversePredicate();
    const Value *lhs = cmp->getOperand(0);
    const Value *rhs = cmp->getOperand(1);
    if (rhs == length) {
        std::swap(lhs, rhs);
        predicate = ICmpInst::getSwappedPredicate(predicate);
    }
    if (lhs != length)
        return false;
    std::optional<APInt> lower;
    if (const auto *literal = dyn_cast<ConstantInt>(rhs)) {
        lower = literal->getValue();
    } else if (const auto *choice = dyn_cast<SelectInst>(rhs)) {
        const auto *whenTrue = dyn_cast<ConstantInt>(choice->getTrueValue());
        const auto *whenFalse = dyn_cast<ConstantInt>(choice->getFalseValue());
        if (whenTrue && whenFalse)
            lower = APIntOps::umin(whenTrue->getValue(), whenFalse->getValue());
    }
    if (!lower)
        return false;
    switch (predicate) {
    case ICmpInst::ICMP_UGT:
        return lower->uge(last);
    case ICmpInst::ICMP_UGE:
    case ICmpInst::ICMP_EQ:
        return lower->ugt(last);
    default:
        return false;
    }
}

bool guarded(BranchInst &check, Value *length, const APInt &last, DominatorTree &dt) {
    for (const DomTreeNode *node = dt.getNode(check.getParent()); node; node = node->getIDom()) {
        const BasicBlock *block = node->getBlock();
        const auto *branch = dyn_cast<BranchInst>(block->getTerminator());
        if (!branch || !branch->isConditional() || branch == &check)
            continue;
        for (unsigned i = 0; i < 2; ++i) {
            BasicBlockEdge edge(block, branch->getSuccessor(i));
            if (edge.isSingleEdge() && dt.dominates(edge, check.getParent()) &&
                impliesLength(branch->getCondition(), i == 0, length, last))
                return true;
        }
    }
    return false;
}

class BoundsElision : public PassInfoMixin<BoundsElision> {
public:
    PreservedAnalyses run(Function &function, FunctionAnalysisManager &analyses) {
        auto &loops = analyses.getResult<LoopAnalysis>(function);
        auto &dom = analyses.getResult<DominatorTreeAnalysis>(function);
        auto &se = analyses.getResult<ScalarEvolutionAnalysis>(function);
        SmallVector<std::pair<BranchInst *, bool>, 8> redundant;
        for (BasicBlock &block : function) {
            Loop *loop = loops.getLoopFor(&block);
            auto *branch = dyn_cast<BranchInst>(block.getTerminator());
            if (!loop || loop->getParentLoop() || !branch || !branch->isConditional())
                continue;
            auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
            if (!cmp)
                continue;
            auto predicate = cmp->getPredicate();
            if (predicate != ICmpInst::ICMP_ULT && predicate != ICmpInst::ICMP_UGE)
                continue;
            bool success = predicate == ICmpInst::ICMP_ULT;
            if (!traps(branch->getSuccessor(success ? 1 : 0)))
                continue;

            Value *index = cmp->getOperand(0);
            Value *length = cmp->getOperand(1);
            if (!isa<Argument>(length))
                continue;
            auto max = maximumIndex(index, loop, se);
            if (max && guarded(*branch, length, *max, dom))
                redundant.emplace_back(branch, success);
        }
        for (auto [branch, value] : redundant)
            branch->setCondition(ConstantInt::get(Type::getInt1Ty(function.getContext()), value));
        return redundant.empty() ? PreservedAnalyses::all() : PreservedAnalyses::none();
    }
};

} // namespace

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
    return {LLVM_PLUGIN_API_VERSION, "BoundsElision", LLVM_VERSION_STRING, [](PassBuilder &pb) {
        pb.registerPipelineParsingCallback(
            [](StringRef name, FunctionPassManager &manager, ArrayRef<PassBuilder::PipelineElement>) {
                if (name != "bounds-elision")
                    return false;
                manager.addPass(BoundsElision());
                return true;
            });
    }};
}
