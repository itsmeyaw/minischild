#pragma once

#include "util/job_runner.h"

// Runs and applies each job within run().
class ImmediateRunner : public JobRunner {
 public:
  void run(Job job) override { job()(); }
  void poll() override {}
};
