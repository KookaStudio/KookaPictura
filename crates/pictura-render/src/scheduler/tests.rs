use super::*;
use rayon::ThreadPoolBuilder;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc::channel;
use std::time::Duration;

#[test]
fn completed_batches_report_weight_once() {
    let job = JobProgress::new();
    job.begin_stage(10);
    pictura_core::job::run(&job, || {
        let calls = AtomicUsize::new(0);
        let work = |_| {
            calls.fetch_add(1, Ordering::Relaxed);
            Ok(())
        };

        run_batch(Some(&job), 4, (0..2).into_par_iter(), work).unwrap();
        assert_eq!(job.permille(), 400);
        run_batch(Some(&job), 6, (0..3).into_par_iter(), work).unwrap();
        assert_eq!(job.permille(), 999);
        assert_eq!(calls.load(Ordering::Relaxed), 5);
    })
    .unwrap();
    assert_eq!(job.permille(), 1000);
}

#[test]
fn cancelled_batches_report_no_progress() {
    let job = JobProgress::new();
    job.begin_stage(32);
    let pool = ThreadPoolBuilder::new().num_threads(1).build().unwrap();
    let calls = AtomicUsize::new(0);
    let work = |_| {
        calls.fetch_add(1, Ordering::Relaxed);
        job.cancel();
        Ok(())
    };

    let run = || pool.install(|| run_batch(Some(&job), 32, (0..32).into_par_iter(), work));
    assert_eq!(run(), Err(Cancelled));
    assert_eq!(calls.load(Ordering::Relaxed), 1);
    assert_eq!(job.permille(), 0);

    assert_eq!(run(), Err(Cancelled));
    assert_eq!(calls.load(Ordering::Relaxed), 1);
    assert_eq!(job.permille(), 0);
}

#[test]
fn cancelled_batch_joins_running_tasks() {
    let job = JobProgress::new();
    job.begin_stage(4);
    run_batch(Some(&job), 1, (0..1).into_par_iter(), |_| Ok(())).unwrap();

    let (left_entered, right_peer) = channel();
    let (right_entered, left_peer) = channel();
    let (cancelled_tx, cancelled_rx) = channel();
    let tasks = [
        (left_entered, left_peer, Ok(cancelled_tx)),
        (right_entered, right_peer, Err(cancelled_rx)),
    ];
    let finished = AtomicUsize::new(0);
    let pool = ThreadPoolBuilder::new().num_threads(2).build().unwrap();
    let timeout = Duration::from_secs(5);
    let result = pool.install(|| {
        run_batch(
            Some(&job),
            2,
            tasks.into_par_iter(),
            |(entered, peer, signal)| {
                entered.send(()).unwrap();
                peer.recv_timeout(timeout).expect("peer did not start");
                match signal {
                    Ok(sender) => {
                        job.cancel();
                        sender.send(()).unwrap();
                    }
                    Err(receiver) => receiver.recv_timeout(timeout).expect("peer did not cancel"),
                }
                assert!(job.cancelled());
                finished.fetch_add(1, Ordering::Relaxed);
                Ok(())
            },
        )
    });

    assert_eq!(result, Err(Cancelled));
    assert_eq!(finished.load(Ordering::Relaxed), 2);
    assert_eq!(job.permille(), 250);
}
