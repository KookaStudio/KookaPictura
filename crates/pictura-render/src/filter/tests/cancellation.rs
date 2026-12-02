use super::*;

#[test]
fn cancel_filter_mask_apron_alpha_parity() {
    let mut source = varied_layer(64, 64);
    let alpha = source
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap();
    alpha.data = (0..64 * 64)
        .map(|i| (i % 256) as u8)
        .collect::<Vec<_>>()
        .into();
    let mask = LayerMask {
        rect: rect(0, 0, 64, 64),
        data: Some((0..64 * 64).map(|i| (i % 256) as u8).collect()),
        ..Default::default()
    };
    let coverage = mask.edit_coverage().unwrap();
    let region = rect(8, 8, 56, 56);
    let filters = [
        Filter::GaussianBlur { radius: 3.0 },
        Filter::SurfaceBlur {
            radius: 3,
            threshold: 20,
        },
        Filter::AddNoise {
            amount: 10.0,
            distribution: NoiseDistribution::Uniform,
            monochromatic: false,
            seed: 42,
        },
    ];
    for filter in filters {
        let mut expected = source.clone();
        let mut actual = source.clone();
        apply_filter_region(&mut expected, &filter, Some(&coverage), false, region).unwrap();
        let token = pictura_core::job::JobProgress::new();
        pictura_core::job::scope(&token, || {
            apply_filter_region(&mut actual, &filter, Some(&coverage), false, region)
        })
        .unwrap();
        for id in [-1, 0, 1, 2] {
            assert_eq!(
                chan(&actual, id),
                chan(&expected, id),
                "{filter:?} channel {id}"
            );
            assert_eq!(
                chan(&actual, id)[0],
                chan(&source, id)[0],
                "outside region: {id}"
            );
        }
        if matches!(filter, Filter::GaussianBlur { .. }) {
            for id in [-1, 0] {
                assert!(
                    chan(&actual, id)
                        .iter()
                        .zip(chan(&source, id))
                        .any(|(a, b)| a != b),
                    "moving filter must alter masked channel {id}"
                );
            }
        }
    }
}

#[test]
fn cancel_filter_pipeline_stages() {
    for stage in [
        "extract",
        "alpha-allocate",
        "buffer-allocate",
        "extract-tile",
        "mask-blend",
        "writeback-tile",
        "writeback-after-row",
    ] {
        let source = varied_layer(256, 256);
        let baseline = [-1, 0, 1, 2].map(|id| chan(&source, id).to_vec());
        let token = pictura_core::job::JobProgress::new();
        let checkpoint = super::cancel_test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let mut layer = source;
            let mask = LayerMask {
                rect: rect(0, 0, 256, 256),
                data: Some(vec![127u8; 256 * 256].into()),
                ..Default::default()
            };
            let coverage = mask.edit_coverage().unwrap();
            let result = pictura_core::job::scope(&worker_token, || {
                apply_filter(
                    &mut layer,
                    &Filter::GaussianBlur { radius: 3.0 },
                    Some(&coverage),
                    false,
                )
            });
            (result, layer)
        });
        let reached = checkpoint.wait();
        token.cancel();
        checkpoint.release();
        let (result, layer) = worker.join().expect("filter worker did not panic");
        assert!(reached, "filter never reached checkpoint {stage}");
        assert!(
            !checkpoint.did_work(),
            "cancelled worker continued after {stage}"
        );
        if [
            "writeback-after-row",
            "alpha-allocate",
            "buffer-allocate",
            "writeback-tile",
        ]
        .contains(&stage)
        {
            assert!(
                checkpoint.completed_units() >= 1,
                "no writeback row was staged"
            );
        }
        assert!(matches!(result, Err(FilterError::Cancelled)));
        for (i, id) in [-1, 0, 1, 2].into_iter().enumerate() {
            assert_eq!(chan(&layer, id), baseline[i], "{stage} channel {id}");
        }
    }
}
